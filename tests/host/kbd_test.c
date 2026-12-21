/* Host test for keyboard reports from a device on the mouse board (B): the real hid_parser.c,
   hid_report.c and keyboard.c against stubs, checking what B sends on to A. */
#include <assert.h>
#include <stdio.h>
#include "main.h"
#include "hid_report.h"

device_t global_state;

static hid_keyboard_report_t sent;
static int sent_count;

void queue_packet(const uint8_t *data, enum packet_type_e type, int len) {
    if (type != KEYBOARD_REPORT_MSG)
        return;
    memcpy(&sent, data, sizeof sent);
    sent_count++;
}

/* Everything else keyboard.c and hid_report.c reach for, none of it used here */
#define HOTKEY(name) void name(device_t *s, hid_keyboard_report_t *r) {}
HOTKEY(output_toggle_hotkey_handler) HOTKEY(mouse_zoom_hotkey_handler) HOTKEY(switchlock_hotkey_handler)
HOTKEY(screenlock_hotkey_handler) HOTKEY(toggle_gaming_mode_handler) HOTKEY(wipe_config_hotkey_handler)
HOTKEY(enable_screensaver_pong_hotkey_handler) HOTKEY(enable_screensaver_jitter_hotkey_handler)
HOTKEY(disable_screensaver_hotkey_handler) HOTKEY(screen_border_hotkey_handler)
HOTKEY(config_enable_hotkey_handler) HOTKEY(fw_upgrade_hotkey_handler_A) HOTKEY(fw_upgrade_hotkey_handler_B)
void process_mouse_report(uint8_t *r, int l, uint8_t i, hid_interface_t *f) {}
void blink_led(device_t *s) {}
void queue_cc_packet(uint8_t *r, device_t *s) {}
void queue_system_packet(uint8_t *r, device_t *s) {}
bool queue_try_add(queue_t *q, const void *r) { return true; }
bool queue_try_peek(queue_t *q, void *r) { return false; }
bool queue_try_remove(queue_t *q, void *r) { return false; }
uint64_t time_us_64(void) { return 0; }
bool tud_suspended(void) { return false; }
bool tud_remote_wakeup(void) { return true; }
bool tud_hid_n_ready(uint8_t i) { return true; }
uint8_t tud_hid_n_get_protocol(uint8_t i) { return 1; }
bool tud_hid_n_report(uint8_t i, uint8_t id, void const *r, uint16_t l) { return true; }
bool tud_hid_keyboard_report(uint8_t id, uint8_t m, uint8_t k[6]) { return true; }

/* Logitech G600 (046d:c24a) keyboard interface: report 1 is modifiers + 5 keys, no reserved byte */
static const uint8_t g600_kbd[] = {
    0x05, 0x01, 0x09, 0x06, 0xa1, 0x01, 0x85, 0x01, 0x05, 0x07, 0x19, 0xe0, 0x29, 0xe7, 0x15, 0x00,
    0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02, 0x75, 0x08, 0x95, 0x05, 0x15, 0x00, 0x26, 0xa4,
    0x00, 0x19, 0x00, 0x2a, 0xa4, 0x00, 0x81, 0x00, 0xc0, 0x06, 0x80, 0xff, 0x09, 0x80, 0xa1, 0x01,
    0x85, 0x80, 0x09, 0x80, 0x75, 0x08, 0x95, 0x05, 0x81, 0x02, 0x85, 0xf6, 0x09, 0xf6, 0x75, 0x08,
    0x95, 0x07, 0x81, 0x02, 0x85, 0xf0, 0x09, 0xf0, 0x95, 0x03, 0xb1, 0x02, 0x85, 0xf1, 0x09, 0xf1,
    0x95, 0x07, 0xb1, 0x02, 0x85, 0xf2, 0x09, 0xf2, 0x95, 0x04, 0xb1, 0x02, 0x85, 0xf3, 0x09, 0xf3,
    0x95, 0x99, 0xb1, 0x02, 0x85, 0xf4, 0x09, 0xf4, 0x95, 0x99, 0xb1, 0x02, 0x85, 0xf5, 0x09, 0xf5,
    0x95, 0x99, 0xb1, 0x02, 0x85, 0xf6, 0x09, 0xf6, 0x95, 0x07, 0xb1, 0x02, 0x85, 0xf7, 0x09, 0xf7,
    0x75, 0x08, 0x95, 0x1f, 0x81, 0x02, 0xc0,
};

/* Feed one raw report to the receiver the parser picked, as tuh_hid_report_received_cb does */
static void receive(hid_interface_t *iface, uint8_t *raw, int len) {
    process_report_f receiver = report_receivers[iface->report_handler[raw[0]]];
    if (receiver != NULL)
        receiver(raw, len, 1, iface);
}

int main(void) {
    static hid_interface_t iface;
    global_state.board_role    = OUTPUT_B;
    global_state.active_output = OUTPUT_A;
    iface.protocol             = HID_PROTOCOL_REPORT;
    parse_report_descriptor(&iface, g600_kbd, sizeof g600_kbd);
    assert(iface.uses_report_id);
    assert(iface.report_handler[1] == REPORT_RECEIVER_KEYBOARD);

    /* Left Shift + "1" + "2", as G600 side buttons send them: 7 bytes. The bytes after the
       report's end hold junk, which must not turn into keys. */
    uint8_t raw[64];
    memset(raw, 0x2c, sizeof raw);
    memcpy(raw, (uint8_t[]){0x01, 0x02, 0x1e, 0x1f, 0, 0, 0}, 7);
    receive(&iface, raw, 7);
    assert(sent_count == 1);
    assert(sent.modifier == 0x02);
    assert(sent.keycode[0] == 0x1e && sent.keycode[1] == 0x1f);
    for (int i = 2; i < 6; i++)
        assert(sent.keycode[i] == 0);

    /* Release */
    memcpy(raw, (uint8_t[]){0x01, 0, 0, 0, 0, 0, 0}, 7);
    receive(&iface, raw, 7);
    assert(sent_count == 2);
    assert(sent.modifier == 0 && sent.keycode[0] == 0);

    /* A report cut short after one key: the stale bytes after it are not keys */
    memcpy(raw, (uint8_t[]){0x01, 0x00, 0x1e, 0x2c, 0x2c, 0x2c, 0x2c}, 7);
    receive(&iface, raw, 3);
    assert(sent_count == 3);
    assert(sent.keycode[0] == 0x1e && sent.keycode[1] == 0);
    memcpy(raw, (uint8_t[]){0x01, 0, 0, 0, 0, 0, 0}, 7);
    receive(&iface, raw, 7);
    assert(sent_count == 4);

    /* The vendor report 0x80 on the same interface is not a key */
    memcpy(raw, (uint8_t[]){0x80, 1, 2, 3, 4, 5}, 6);
    receive(&iface, raw, 6);
    assert(sent_count == 4);

    /* Boot protocol keeps the 8-byte minimum */
    iface.protocol = HID_PROTOCOL_BOOT;
    memcpy(raw, (uint8_t[]){0x01, 0x02, 0x1e, 0, 0, 0, 0}, 7);
    receive(&iface, raw, 7);
    assert(sent_count == 4);

    puts("kbd: G600 side-button keys reach the other board");
    return 0;
}
