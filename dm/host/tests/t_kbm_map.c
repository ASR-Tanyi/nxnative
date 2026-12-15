// Mac front end keyboard + mouse map (kbm_map.h): the default keys, slow walk (input_map.h IM_SLOW), the default mouse buttons, mouse button state, DM_MOUSE_MAP,
// and mouse look's stick (DM_MOUSE_LOOK, the speed over the last ticks, the sum of two stick sources).
#include "../kbm_map.h"

static int checks, fails;
#define CHECK(c, msg) do { checks++; if (!(c)) { fails++; fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); } } while (0)

int main(void) {
    key_map k; kbm_keys_default(&k);
    CHECK(key_map_fn(&k, 14) == 0 && key_map_fn(&k, 56) == 1 && key_map_fn(&k, 60) == 1 && key_map_fn(&k, 49) == 2, "E = A, left and right Shift = B, Space = X");
    CHECK(key_map_fn(&k, 3) == 4 && key_map_fn(&k, 8) == 5 && key_map_fn(&k, 12) == 6 && key_map_fn(&k, 15) == 7, "F C = LS RS, Q R = L R");
    CHECK(key_map_fn(&k, 48) == 10 && key_map_fn(&k, 17) == 11, "Tab = +, T = -");
    CHECK(key_map_fn(&k, 18) == 12 && key_map_fn(&k, 19) == 13 && key_map_fn(&k, 20) == 14 && key_map_fn(&k, 7) == 15, "1 2 3 X = D-pad left up right down");
    CHECK(key_map_fn(&k, 13) == IM_LUP && key_map_fn(&k, 0) == IM_LLEFT && key_map_fn(&k, 1) == IM_LDOWN && key_map_fn(&k, 2) == IM_LRIGHT && key_map_fn(&k, 6) == IM_SLOW, "WASD left stick, Z slow");
    int bound = 0; for (int c = 0; c < IM_KEYS; c++) if (k.fn[c] >= 0) bound++;
    CHECK(bound == 19, "nothing else is bound (J K U I, the arrows, Return, [ ] and Shake are free)");

    // Slow walk: the left stick part way while Z is held, the right stick untouched
    key_state st; key_state_clear(&st);
    int32_t lx, ly, rx, ry;
    key_state_event(&st, &k, 13, 1, 0); key_state_event(&st, &k, 2, 1, 0);
    key_state_sticks(st.held, &lx, &ly, &rx, &ry);
    CHECK(lx == DM_STICK_MAX && ly == DM_STICK_MAX, "W + D: full push");
    CHECK(key_state_event(&st, &k, 6, 1, 0) == 1, "Z press");
    key_state_sticks(st.held, &lx, &ly, &rx, &ry);
    CHECK(lx == DM_STICK_MAX * 40 / 100 && ly == DM_STICK_MAX * 40 / 100 && rx == 0 && ry == 0, "W + D + Z: the left stick at 40 %");
    CHECK(key_state_buttons(st.held) == 0, "Slow is no button");
    key_state_event(&st, &k, 6, 0, 0);
    key_state_sticks(st.held, &lx, &ly, &rx, &ry);
    CHECK(lx == DM_STICK_MAX && ly == DM_STICK_MAX, "Z released: full push again");
    CHECK(key_map_parse(&k, "Slow=50") == 0 && key_map_fn(&k, 50) == IM_SLOW && key_map_fn(&k, 6) == -1, "DM_KEYMAP moves Slow");
    CHECK(input_map_valid("Slow=6,A=14", 0), "the launcher's check accepts Slow");

    // Mouse buttons
    mouse_map m; mouse_map_default(&m);
    CHECK(mouse_map_fn(&m, 0) == 3 && mouse_map_fn(&m, 1) == 9 && mouse_map_fn(&m, 2) == 8 && mouse_map_fn(&m, 3) == -1 && mouse_map_fn(&m, 4) == -1, "left Y, right ZR, middle ZL, 4 and 5 none");
    CHECK(mouse_map_fn(&m, -1) == -1 && mouse_map_fn(&m, 5) == -1, "buttons past the table hold none");
    mouse_state ms; mouse_state_clear(&ms);
    CHECK(mouse_state_event(&ms, &m, 0, 1) == 1 && mouse_state_event(&ms, &m, 1, 1) == 1, "left and right press");
    CHECK(key_state_buttons(ms.held) == (DM_BTN_Y | DM_BTN_ZR), "they hold Y and ZR");
    CHECK(mouse_state_event(&ms, &m, 0, 1) == 0 && mouse_state_event(&ms, &m, 3, 1) == 0 && mouse_state_event(&ms, &m, 7, 1) == 0, "a repeat, an unmapped and an unknown button change nothing");
    m.fn[1] = 2;   // the map changes while right is held: its release still lets go of ZR
    CHECK(mouse_state_event(&ms, &m, 1, 0) == 1 && key_state_buttons(ms.held) == DM_BTN_Y, "right release drops ZR");
    CHECK(mouse_state_event(&ms, &m, 0, 0) == 1 && ms.held == 0 && mouse_state_event(&ms, &m, 0, 0) == 0, "left release; a second release is a no-op");

    // DM_MOUSE_MAP
    mouse_map_default(&m);
    CHECK(mouse_map_parse(&m, "Touch=lmb,Y=MB4,ZL=none") == 0, "Touch, a move and none parse (button names are case-insensitive)");
    CHECK(mouse_map_fn(&m, 0) == KBM_TOUCH && mouse_map_fn(&m, 3) == 3 && mouse_map_fn(&m, 2) == -1 && mouse_map_fn(&m, 1) == 9, "LMB touch, MB4 Y, MMB free, RMB still ZR");
    mouse_state_clear(&ms);
    CHECK(mouse_state_event(&ms, &m, 0, 1) == 0 && ms.held == 0, "a Touch button holds no function");
    CHECK(mouse_map_parse(&m, "pinch=RMB") == 0 && mouse_map_fn(&m, 1) == KBM_PINCH && mouse_state_event(&ms, &m, 1, 1) == 0 && ms.held == 0, "Pinch parses and holds no function");
    CHECK(mouse_map_parse(&m, "ZR=RMB") == 0, "ZR back on RMB");
    CHECK(mouse_map_parse(&m, "ZL=RMB,LUp=MMB") == 0 && mouse_map_fn(&m, 1) == 8 && mouse_map_fn(&m, 2) == IM_LUP, "ZL takes RMB (ZR left unbound), a stick direction on MMB");
    CHECK(mouse_map_parse(&m, "Y=Left,Foo=LMB,A,B=MB6") == 4 && mouse_map_fn(&m, 0) == KBM_TOUCH && mouse_map_fn(&m, 3) == 3, "bad entries are counted and left out");


    // Mouse look
    CHECK(mouse_look_speed(NULL) == 800 && mouse_look_speed("") == 800 && mouse_look_speed("1200") == 1200, "DM_MOUSE_LOOK: unset or empty is 800, a number is itself");
    CHECK(mouse_look_speed("0") == 0 && mouse_look_speed("-5") == 0 && mouse_look_speed("abc") == 0, "0, negative and not a number turn it off");
    mouse_look l; mouse_look_clear(&l);
    mouse_look_tick(&l, 8, 0, 0.01, 800, &rx, &ry);
    CHECK(rx == DM_STICK_MAX && ry == 0, "8 points right in 10 ms (800 points/s): full right");
    mouse_look_tick(&l, 0, 0, 0.01, 800, &rx, &ry);
    CHECK(rx == DM_STICK_MAX / 2 && ry == 0, "a still tick: half, the speed over the window");
    mouse_look_tick(&l, 0, 0, 0.01, 800, &rx, &ry);
    mouse_look_tick(&l, 0, 0, 0.01, 800, &rx, &ry);
    CHECK(rx == 0 && ry == 0, "the motion leaves the window after three ticks: at rest");
    mouse_look_clear(&l);
    mouse_look_tick(&l, 0, 2, 0.01, 800, &rx, &ry);
    CHECK(rx == 0 && ry == -DM_STICK_MAX / 4, "2 points down in 10 ms (200 points/s): the stick a quarter down");
    mouse_look_clear(&l);
    mouse_look_tick(&l, -100, -100, 0.01, 800, &rx, &ry);
    CHECK(rx == -DM_STICK_MAX && ry == DM_STICK_MAX, "fast left and up: full, no further");
    mouse_look_tick(&l, 5, 0, 0, 0, &rx, &ry);
    CHECK(rx == 0 && ry == 0, "off (0 points/s) is at rest");
    mouse_look_clear(&l);
    mouse_look_tick(&l, 5, 5, 0, 800, &rx, &ry);
    CHECK(rx == 0 && ry == 0, "no time passed: at rest");
    CHECK(kbm_stick_add(30000, 30000) == DM_STICK_MAX && kbm_stick_add(-30000, -30000) == -DM_STICK_MAX && kbm_stick_add(1000, -400) == 600, "two sources add, kept on the stick");

    fprintf(stderr, "kbm_map: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
