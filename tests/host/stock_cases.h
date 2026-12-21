/* Default build: stock v0.80 horizontal behaviour must be unchanged */
static void run_cases(void) {
    printf("stock layout (DH_LAYOUT_STACKED off)\n");
    setup_hosts(2560, 1440, 2560, 1440, 1.0);

    setup_device();
    travel(0, -3000, 50);
    CHECK(active() == OUTPUT_A && index_a() == 1 && global_state.pointer_y == 0, "up is a wall in stock");
    CHECK(last()->r.mode == ABSOLUTE, "stock primary is absolute");

    setup_device();
    travel(3000, 0, 50);
    CHECK(index_a() == 2 && global_state.relative_mouse, "stock: right from A primary goes to A screen 2");
    move(5, 0);
    CHECK(last()->r.mode == RELATIVE && last()->r.x == 5, "stock: relative on screen 2");
    travel(-2000, 0, 50); /* back across screen 2's 2048-count width */
    CHECK(index_a() == 1 && !global_state.relative_mouse, "stock: back to A primary");
    travel(-3000, 0, 50);
    CHECK(active() == OUTPUT_B && global_state.pointer_x > MAX_SCREEN_COORD / 2, "stock: left from A primary to B, entering at its right");
    CHECK(last()->output == OUTPUT_B && last()->r.mode == ABSOLUTE, "stock: B gets absolute");
    travel(-3000, 0, 50);
    travel(0, -3000, 50);
    CHECK(active() == OUTPUT_B, "stock: B left and top are walls");
    travel(3000, 0, 50);
    CHECK(active() == OUTPUT_A && index_a() == 1, "stock: right from B to A primary");
}
