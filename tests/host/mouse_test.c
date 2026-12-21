/*
 * Host tests for src/mouse.c (the real file, compiled against tests/host/stub).
 * Run: tests/host/run.sh
 *
 * Each test feeds boot-protocol mouse reports into process_mouse_report() and checks:
 *  - the HID reports the firmware emits: destination output, ABSOLUTE or RELATIVE, axis, sign
 *  - the logical state: active output, screen index, relative mode
 *  - where a simple model of Windows would put the cursor (absolute = primary only,
 *    relative = moves by gain * counts, clamped to the monitors). This model is NOT hardware
 *    evidence: it only shows the reports are consistent with the documented Windows behaviour.
 */
#include "main.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

device_t global_state;
static uint64_t now_us = 1000000;
static int failures;

#define CHECK(cond, ...)                                                                 \
    do {                                                                                 \
        if (!(cond)) {                                                                   \
            failures++;                                                                  \
            printf("  FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond);                      \
            printf(__VA_ARGS__);                                                         \
            printf("\n");                                                                \
        }                                                                                \
    } while (0)

/* ---------- Stubs for what mouse.c calls ---------- */

typedef struct { int output; mouse_report_t r; } emitted_t;
static emitted_t emitted[1 << 20];
static int n_emitted;

static void host_apply(int output, mouse_report_t *r);

static void record(mouse_report_t *r) {
    int output = global_state.active_output;
    if (n_emitted < (1 << 20))
        emitted[n_emitted++] = (emitted_t){output, *r};
    host_apply(output, r);
}

bool queue_try_add(queue_t *q, const void *r) { record((mouse_report_t *)r); return true; }
bool queue_try_peek(queue_t *q, void *r) { return false; }
bool queue_try_remove(queue_t *q, void *r) { return false; }
void queue_packet(const uint8_t *data, enum packet_type_e type, int len) {
    if (type == MOUSE_REPORT_MSG)
        record((mouse_report_t *)data);
}
uint64_t time_us_64(void) { return now_us; }
int32_t get_report_value(uint8_t *r, int len, report_val_t *v) { return 0; }
bool tud_suspended(void) { return false; }
bool tud_remote_wakeup(void) { return true; }
bool tud_hid_n_ready(uint8_t i) { return true; }
uint8_t tud_hid_n_get_protocol(uint8_t i) { return 1; }
bool tud_mouse_report(uint8_t m, uint8_t b, int16_t x, int16_t y, int8_t w, int8_t p) { return true; }

/* Mirrors set_active_output() in src/handlers.c, minus LEDs, UART and key release */
void set_active_output(device_t *state, uint8_t new_output) {
    state->active_output = new_output;
#ifdef DH_LAYOUT_STACKED
    stacked_reset(state, false);
#endif
}

/* ---------- Windows host model ---------- */

typedef struct { double x0, y0, x1, y1; } rect_t;
typedef struct {
    rect_t mon[2]; /* [0] = primary at (0,0); [1] = second monitor */
    int n_mon;
    double gain;   /* Windows pointer pixels per relative count */
    double x, y;   /* cursor, virtual-desktop pixels */
} host_t;

static host_t host[2];

static bool in_rect(rect_t *r, double x, double y) { return x >= r->x0 && x < r->x1 && y >= r->y0 && y < r->y1; }
static double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

static int host_monitor(host_t *h) {
    for (int i = 0; i < h->n_mon; i++)
        if (in_rect(&h->mon[i], h->x, h->y))
            return i;
    return -1;
}

static void host_apply(int output, mouse_report_t *r) {
    host_t *h = &host[output];
    rect_t *p = &h->mon[0];

    if (r->mode == ABSOLUTE) { /* Windows maps absolute HID to the primary only */
        h->x = p->x0 + (p->x1 - p->x0 - 1) * r->x / MAX_SCREEN_COORD;
        h->y = p->y0 + (p->y1 - p->y0 - 1) * r->y / MAX_SCREEN_COORD;
        return;
    }
    double nx = h->x + r->x * h->gain, ny = h->y + r->y * h->gain;
    for (int i = 0; i < h->n_mon; i++)
        if (in_rect(&h->mon[i], nx, ny)) {
            h->x = nx, h->y = ny;
            return;
        }
    /* Off every monitor: stay on the current one, clamped to its edges */
    int m  = host_monitor(h);
    rect_t *c = &h->mon[m < 0 ? 0 : m];
    h->x = clampd(nx, c->x0, c->x1 - 1);
    h->y = clampd(ny, c->y0, c->y1 - 1);
}

/* Desktop A: primary W x H, upper monitor directly above with centers aligned */
static void setup_hosts(double pw, double ph, double uw, double uh, double gain) {
    double ux = (pw - uw) / 2;
    host[0] = (host_t){{{0, 0, pw, ph}, {ux, -uh, ux + uw, 0}}, 2, gain, pw / 2, ph / 2};
    host[1] = (host_t){{{0, 0, 1920, 1200}}, 1, 1.0, 960, 600};
}

/* ---------- Device setup and input ---------- */

static hid_interface_t iface = {.protocol = HID_PROTOCOL_BOOT};

/* The owner's exported v0.80 settings */
static void setup_device(void) {
    memset(&global_state, 0, sizeof(global_state));
    output_t a = {.number = OUTPUT_A, .screen_count = 2, .screen_index = 1, .speed_x = 16, .speed_y = 28,
                  .border = {0, MAX_SCREEN_COORD}, .os = WINDOWS, .pos = RIGHT};
    output_t b = {.number = OUTPUT_B, .screen_count = 1, .screen_index = 1, .speed_x = 16, .speed_y = 28,
                  .border = {0, MAX_SCREEN_COORD}, .os = WINDOWS, .pos = LEFT};
    global_state.config.output[OUTPUT_A] = a;
    global_state.config.output[OUTPUT_B] = b;
    global_state.config.jump_threshold   = 0;
    global_state.tud_connected           = true;
    global_state.board_role              = OUTPUT_A;
    set_active_output(&global_state, OUTPUT_A);
    global_state.pointer_x = global_state.pointer_y = MAX_SCREEN_COORD / 2;
    n_emitted = 0;
    now_us += 1000000;
}

static uint8_t buttons;

/* One mouse report; time moves 1 ms per report (1000 Hz mouse) */
static void move(int dx, int dy) {
    assert(dx >= -127 && dx <= 127 && dy >= -127 && dy <= 127);
    hid_mouse_report_t r = {.buttons = buttons, .x = dx, .y = dy};
    now_us += 1000;
    process_mouse_report((uint8_t *)&r, sizeof(r), 0, &iface);
}

/* Move by (dx, dy) counts in reports of at most `step` counts per axis */
static void travel(int dx, int dy, int step) {
    assert(step > 0 && step <= 127); /* boot reports carry int8 deltas */
    while (dx || dy) {
        int sx = dx > step ? step : dx < -step ? -step : dx;
        int sy = dy > step ? step : dy < -step ? -step : dy;
        move(sx, sy);
        dx -= sx, dy -= sy;
    }
}

/* Repeat one report until the active output or A's screen changes; returns reports sent */
static int until_switch(int dx, int dy) {
    int output = global_state.active_output, index = global_state.config.output[OUTPUT_A].screen_index;
    for (int i = 1; i <= 5000; i++) {
        move(dx, dy);
        if (global_state.active_output != output || global_state.config.output[OUTPUT_A].screen_index != index)
            return i;
    }
    return 0;
}

static void idle(int ms) { now_us += ms * 1000; }

static output_t *out(int i) { return &global_state.config.output[i]; }
static int active(void) { return global_state.active_output; }
static int index_a(void) { return out(OUTPUT_A)->screen_index; }
static emitted_t *last(void) { return &emitted[n_emitted - 1]; }

/* Where the model cursor is: "A0" primary, "A1" upper, "B0" laptop */
static bool host_on(int output, int monitor) {
    return active() == output && host_monitor(&host[output]) == monitor;
}

#ifdef DH_LAYOUT_STACKED
#include "stacked_cases.h"
#else
#include "stock_cases.h"
#endif

int main(void) {
    run_cases();
    printf("%s\n", failures ? "FAILED" : "OK");
    return failures != 0;
}
