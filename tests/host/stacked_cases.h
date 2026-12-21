/* DH_LAYOUT_STACKED: the routing table in docs/stacked-layout.md */

static void route_cases(void) {
    printf("routes\n");
    setup_hosts(2560, 1440, 2560, 1440, 1.0);

    /* A primary -> top -> A upper */
    setup_device();
    until_switch(0, -20);
    CHECK(active() == OUTPUT_A && index_a() == 2 && global_state.relative_mouse, "primary top -> upper");
    CHECK(last()->output == OUTPUT_A && last()->r.mode == ABSOLUTE && last()->r.y == 0,
          "crossing report parks the cursor on the primary top edge (got mode %d y %d)", last()->r.mode, last()->r.y);
    int16_t x_at_cross = global_state.pointer_x;
    move(0, -10);
    CHECK(last()->r.mode == RELATIVE && last()->r.y == -10 && last()->r.x == 0, "upper: relative, Y up");
    CHECK(host_on(OUTPUT_A, 1), "model cursor on upper");
    CHECK(fabs(host[0].x - 1280) < 2, "horizontal position kept: %.0f", host[0].x);

    /* Sustained movement on the upper: never an absolute report, never back on the primary */
    int first = n_emitted;
    travel(400, -900, 30);
    travel(-800, 300, 30);
    bool all_rel = true;
    for (int i = first; i < n_emitted; i++)
        all_rel &= emitted[i].r.mode == RELATIVE && emitted[i].output == OUTPUT_A;
    CHECK(all_rel, "sustained upper movement stays relative on A");
    CHECK(host_on(OUTPUT_A, 1) && index_a() == 2, "still on upper");

    /* Upper edges other than bottom are walls: left never reaches the laptop */
    travel(-20000, 0, 100);
    CHECK(active() == OUTPUT_A && index_a() == 2, "upper left is a wall");
    travel(40000, 0, 100);
    CHECK(active() == OUTPUT_A && index_a() == 2, "upper right is a wall");
    travel(0, -20000, 100);
    CHECK(active() == OUTPUT_A && index_a() == 2 && global_state.pointer_y == 0, "upper top is a wall");

    /* A upper -> bottom -> A primary */
    travel(-20000, 0, 100);
    travel(10000 / 16, 0, 100); /* known x after the left wall */
    until_switch(0, 25);
    CHECK(index_a() == 1 && !global_state.relative_mouse && active() == OUTPUT_A, "upper bottom -> primary");
    move(0, 3);
    CHECK(last()->r.mode == ABSOLUTE && last()->output == OUTPUT_A && last()->r.y < 200,
          "back to absolute near the primary top (y %d)", last()->r.y);
    CHECK(host_on(OUTPUT_A, 0), "model cursor on primary");

    /* Primary right and bottom are walls */
    travel(40000, 0, 100);
    CHECK(active() == OUTPUT_A && index_a() == 1, "primary right is a wall");
    travel(0, 40000, 100);
    CHECK(active() == OUTPUT_A && index_a() == 1, "primary bottom is a wall");

    /* A primary -> left -> B, vertical position kept */
    travel(0, -12000 / 28, 50);
    int16_t y_before = global_state.pointer_y;
    until_switch(-100, 0);
    CHECK(active() == OUTPUT_B && global_state.pointer_x == MAX_SCREEN_COORD, "primary left -> B right edge");
    CHECK(abs(global_state.pointer_y - y_before) < 30, "B keeps vertical position (%d vs %d)", global_state.pointer_y, y_before);
    move(-1, 0);
    CHECK(last()->output == OUTPUT_B && last()->r.mode == ABSOLUTE, "B gets absolute");

    /* B walls */
    travel(-40000, 0, 100);
    travel(0, -40000, 100);
    travel(0, 40000, 100);
    CHECK(active() == OUTPUT_B, "B left/top/bottom are walls");

    /* B -> right -> A primary, vertical position kept */
    travel(0, -20000 / 28, 50);
    y_before = global_state.pointer_y;
    until_switch(100, 0);
    CHECK(active() == OUTPUT_A && index_a() == 1 && global_state.pointer_x == MIN_SCREEN_COORD, "B right -> A primary left edge");
    CHECK(abs(global_state.pointer_y - y_before) < 30, "A keeps vertical position");
    move(1, 0);
    CHECK(last()->output == OUTPUT_A && last()->r.mode == ABSOLUTE, "A primary absolute after return from B");
    (void)x_at_cross;
}

static void corner_cases(void) {
    printf("corners, resting, bounce\n");
    setup_hosts(2560, 1440, 2560, 1440, 1.0);

    /* Primary top-right corner moving up-right: right is a wall, so up wins */
    setup_device();
    travel(40000, -40000, 100);
    CHECK(index_a() == 2, "up-right in the primary top-right corner goes up");

    /* Primary top-left corner moving up-left: left (to B) wins, exactly one switch */
    setup_device();
    travel(-1020, 0, 100); /* x = 63 */
    travel(0, -585, 100);  /* y = 3 */
    CHECK(index_a() == 1 && global_state.pointer_x == 63 && global_state.pointer_y == 3, "in the corner");
    idle(500);
    move(-50, -50);
    CHECK(active() == OUTPUT_B && index_a() == 1, "up-left in the corner: horizontal first, to B");

    /* Diagonal double jump: B top-right corner up-right lands on A primary, not straight on to upper */
    setup_device();
    travel(-40000, 0, 100);
    travel(0, -40000, 100);
    CHECK(active() == OUTPUT_B, "on B");
    until_switch(100, -100);
    CHECK(active() == OUTPUT_A && index_a() == 1, "B top-right corner up-right -> A primary");
    for (int i = 0; i < DH_STACKED_HOLDOFF_MS - 10; i++)
        move(30, -30); /* keeps pushing up-right */
    CHECK(active() == OUTPUT_A && index_a() == 1, "no double jump to upper (index %d)", index_a());
    idle(500);
    move(0, -20);
    CHECK(index_a() == 2, "deliberate up after the hold-off reaches upper");

    /* Resting on an edge is not an exit */
    setup_device();
    travel(0, -32767 / 28 + 5, 1); /* stop just short of the top */
    int idx = index_a();
    for (int i = 0; i < 200; i++)
        move(i % 2 ? 3 : -3, 0); /* horizontal jiggle along the top edge */
    CHECK(index_a() == idx && active() == OUTPUT_A, "jiggle near the top edge does not switch");

    /* Immediate reversal after entering upper is consistent (no snap past the edge) */
    setup_device();
    until_switch(0, -20);
    CHECK(index_a() == 2, "on upper");
    move(0, 2);
    CHECK(index_a() == 1 && host_on(OUTPUT_A, 0), "reversing straight back lands on primary");
    move(0, 2);
    CHECK(last()->r.mode == ABSOLUTE && last()->r.y < 200, "and is absolute at the top");
}

static void button_cases(void) {
    printf("buttons\n");
    setup_hosts(2560, 1440, 2560, 1440, 1.0);

    setup_device();
    buttons = 1;
    travel(0, -2000, 50);
    CHECK(index_a() == 1 && !global_state.relative_mouse, "held button: primary top is a wall");
    travel(-40000, 0, 100);
    CHECK(active() == OUTPUT_A, "held button: no host switch");
    buttons = 0;
    move(0, 0); /* release */
    CHECK(last()->r.buttons == 0 && last()->r.mode == ABSOLUTE, "release reaches the same HID interface");
    move(-5, 0);
    CHECK(active() == OUTPUT_B, "released: left edge works again");

    setup_device();
    travel(0, -2000, 50);
    CHECK(index_a() == 2, "on upper");
    buttons = 1;
    move(0, 0);
    CHECK(last()->r.mode == RELATIVE && last()->r.buttons == 1, "press on upper goes relative");
    travel(0, 3000, 50);
    CHECK(index_a() == 2, "held button: upper bottom is a wall for the estimate");
    buttons = 0;
    move(0, 0);
    CHECK(last()->r.mode == RELATIVE && last()->r.buttons == 0, "release goes to the same relative interface");
    move(0, 5);
    CHECK(index_a() == 1, "released: bottom exit works");
}

static void mode_cases(void) {
    printf("manual switch, switch lock, gaming\n");
    setup_hosts(2560, 1440, 2560, 1440, 1.0);

    /* Manual switch from the upper: A goes back to its absolute primary */
    setup_device();
    travel(0, -2000, 50);
    CHECK(index_a() == 2 && global_state.relative_mouse, "on upper");
    set_active_output(&global_state, OUTPUT_B); /* Left Ctrl + Caps Lock */
    CHECK(index_a() == 1 && !global_state.relative_mouse, "manual switch resets A to primary");
    move(3, 0);
    CHECK(last()->output == OUTPUT_B && last()->r.mode == ABSOLUTE, "B gets absolute");
    set_active_output(&global_state, OUTPUT_A);
    move(3, 0);
    CHECK(last()->output == OUTPUT_A && last()->r.mode == ABSOLUTE && host_on(OUTPUT_A, 0),
          "back on A: absolute, cursor on primary, index 1");

    /* Switch lock: every edge is a wall */
    setup_device();
    global_state.switch_lock = true;
    travel(0, -2000, 50);
    travel(-40000, 0, 100);
    CHECK(active() == OUTPUT_A && index_a() == 1, "switch lock blocks all exits");

    /* Gaming: relative pass-through, no automatic switching, manual switch still works */
    setup_device();
    global_state.gaming_mode = true;
    move(-7, 4);
    CHECK(last()->r.mode == RELATIVE && last()->r.x == -7 && last()->r.y == 4, "gaming is relative pass-through");
    travel(0, -40000, 100);
    travel(-40000, 0, 100);
    CHECK(active() == OUTPUT_A && index_a() == 1, "gaming: no automatic switches");
    set_active_output(&global_state, OUTPUT_B);
    move(2, 0);
    CHECK(last()->output == OUTPUT_B && last()->r.mode == RELATIVE, "gaming: manual switch to B, still relative");
    set_active_output(&global_state, OUTPUT_A);

    /* Leaving gaming: primary, absolute, centred (mirrors toggle_gaming_mode_handler) */
    global_state.gaming_mode = false;
    stacked_reset(&global_state, true);
    move(1, 0);
    CHECK(last()->r.mode == ABSOLUTE && abs(last()->r.x - 16384) < 100 && abs(last()->r.y - 16384) < 100,
          "gaming exit: absolute at the primary centre");
    CHECK(index_a() == 1 && !global_state.relative_mouse, "gaming exit: index 1");

    /* Gaming entered while on the upper, then left */
    setup_device();
    travel(0, -2000, 50);
    global_state.gaming_mode = true;
    travel(0, 3000, 50);
    CHECK(index_a() == 2, "gaming freezes the index");
    global_state.gaming_mode = false;
    stacked_reset(&global_state, true);
    CHECK(index_a() == 1 && !global_state.relative_mouse, "gaming exit from the upper: index 1");

    /* The mouse's board may hold default settings (A: 1 screen): the build flag still wins */
    setup_device();
    out(OUTPUT_A)->screen_count = 1;
    until_switch(0, -20);
    CHECK(index_a() == 2 && global_state.relative_mouse, "A with a saved screen count of 1 still reaches the upper");

    /* A stale screen_index saved in flash is cleared at boot (main.c calls set_active_output) */
    setup_device();
    out(OUTPUT_A)->screen_index = 2;
    set_active_output(&global_state, OUTPUT_A);
    CHECK(index_a() == 1, "boot clears a saved index");
}

/* Known limit: outside the span the displays share, Windows has nowhere to move the cursor up.
   The firmware believes it is on the upper; the next move down brings both back in step. */
static void narrow_upper_case(void) {
    printf("upper narrower than the primary\n");
    setup_hosts(2560, 1440, 1920, 1080, 1.0);
    setup_device();
    travel(-1000, 0, 50); /* x = 128 px, left of the upper's 320 px edge */
    until_switch(0, -20);
    travel(0, -100, 20);
    CHECK(index_a() == 2 && host_on(OUTPUT_A, 0) && host[0].y == 0, "firmware on upper, Windows cursor held on the primary top");
    until_switch(0, 20);
    move(0, 1);
    CHECK(index_a() == 1 && host_on(OUTPUT_A, 0) && host[0].y < 5, "moving down resynchronises at the primary top");
}

/* upper -> primary -> laptop -> primary -> upper, ten times, on the host model */
static void loop_case(const char *name, double pw, double ph, double uw, double uh, double gain, int step) {
    setup_hosts(pw, ph, uw, uh, gain);
    setup_device();
    travel(0, -2000, step);
    double worst = 0, sum = 0;
    int ok = 1, jumps = 0;

    for (int i = 0; i < 10; i++) {
        travel(37 * (i % 3) - 30, -150, step); /* wander on the upper */
        ok &= host_on(OUTPUT_A, 1) || host_on(OUTPUT_A, 0);

        int guard = 0;
        while (index_a() == 2 && guard++ < 5000)
            move(0, step);
        double hx = host[0].x, hy = host[0].y; /* where Windows had the cursor at the switch */
        move(0, 1);                             /* first absolute report on the primary */
        double jump = hypot(host[0].x - hx, host[0].y - hy);
        worst = fmax(worst, jump), sum += jump, jumps++;
        ok &= host_on(OUTPUT_A, 0) && active() == OUTPUT_A;

        travel(0, 8000 / 28, step);
        until_switch(-2 * step, 0);
        ok &= active() == OUTPUT_B && host_on(OUTPUT_B, 0);

        idle(300);
        until_switch(2 * step, 0);
        ok &= active() == OUTPUT_A && host_on(OUTPUT_A, 0);
        travel(512 + 100 * i, 0, step); /* stay inside the span both displays share */

        idle(300);
        guard = 0;
        while (index_a() == 1 && guard++ < 5000)
            move(0, -step);
        move(0, -step);
        ok &= index_a() == 2 && host_on(OUTPUT_A, 1);
    }
    CHECK(ok, "%s: every leg lands on the right display and host", name);
    printf("  %-40s return jump on the model: mean %4.0f px, worst %4.0f px\n", name, sum / jumps, worst);
}

static void run_cases(void) {
    printf("stacked layout (DH_LAYOUT_STACKED on)\n");
    route_cases();
    corner_cases();
    button_cases();
    mode_cases();
    narrow_upper_case();
    printf("10x loops (model only; gain = Windows px per count; speed 16/28; upper estimate X %d%% Y %d%%)\n",
           DH_STACKED_UPPER_X_PCT, DH_STACKED_UPPER_Y_PCT);
    loop_case("2560x1440 over 2560x1440, gain 1.0, slow", 2560, 1440, 2560, 1440, 1.0, 3);
    loop_case("2560x1440 over 2560x1440, gain 1.0, fast", 2560, 1440, 2560, 1440, 1.0, 60);
    loop_case("1920x1080 over 2560x1440, gain 1.0", 2560, 1440, 1920, 1080, 1.0, 20);
    loop_case("3840x2160 over 2560x1440, gain 1.0", 2560, 1440, 3840, 2160, 1.0, 20);
    loop_case("2560x1440 over 2560x1440, gain 0.5", 2560, 1440, 2560, 1440, 0.5, 20);
    loop_case("2560x1440 over 2560x1440, gain 2.0", 2560, 1440, 2560, 1440, 2.0, 20);
}
