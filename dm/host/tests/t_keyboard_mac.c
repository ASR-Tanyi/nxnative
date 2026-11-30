#include <assert.h>
#include <stdio.h>
#include "../keyboard_mac.h"
#include "../mouse_look.h"

enum { A = 0, D = 2, F = 3, Z = 6, X = 7, C = 8, V = 9, Q = 12, W = 13, E = 14, R = 15,
       T = 17, ONE = 18, TWO = 19, THREE = 20, FOUR = 21, RETURN = 36, J = 38, K = 40, M = 46,
       TAB = 48, SPACE = 49, COMMAND = 55, SHIFT = 56, OPTION = 58, RIGHT_SHIFT = 60, LEFT = 123, RIGHT = 124, UP = 126 };

static void layouts(void) {
    mac_keyboard k = {0};
    const struct { unsigned code; uint64_t classic, mouse; } map[] = {
        {SPACE, DM_BTN_SHAKE, DM_BTN_X}, {E, DM_BTN_R, DM_BTN_A}, {Q, DM_BTN_L, DM_BTN_L},
        {C, DM_BTN_ZR, DM_BTN_RS}, {F, DM_BTN_LS, DM_BTN_LS}, {R, 0, DM_BTN_R},
        {RETURN, DM_BTN_PLUS, DM_BTN_A}, {TAB, DM_BTN_MINUS, DM_BTN_PLUS}, {V, 0, DM_BTN_MINUS}, {T, 0, DM_BTN_MINUS},
        {X, 0, DM_BTN_DOWN}, {ONE, 0, DM_BTN_LEFT}, {TWO, 0, DM_BTN_UP}, {THREE, 0, DM_BTN_RIGHT},
        {FOUR, 0, 0}, {K, DM_BTN_B, 0}, {M, 0, 0}, {RIGHT, DM_BTN_RIGHT, 0},
        {SHIFT, 0, DM_BTN_B}, {OPTION, 0, DM_BTN_DOWN},
    };
    for (int captured = 0; captured <= 1; captured++) {
        mac_keys_layout(&k, MAC_KEYS_AUTO, captured);
        for (unsigned i = 0; i < sizeof map / sizeof map[0]; i++) {
            mac_keys_event(&k, map[i].code, true, false);
            assert(mac_keys_read(&k, 0).buttons == (captured ? map[i].mouse : map[i].classic));
            mac_keys_event(&k, map[i].code, false, true);
            assert(!mac_keys_read(&k, 0).buttons);
        }
    }
    mac_keys_event(&k, W, true, false);
    mac_keys_event(&k, SPACE, true, false);
    mac_keys_layout(&k, MAC_KEYS_AUTO, false);
    assert(!k.mouse_layout && mac_keys_read(&k, 0).ly == DM_STICK_MAX && !mac_keys_read(&k, 0).buttons);
    assert(!mac_keys_event(&k, SPACE, false, false));   // the release cannot turn jump into shake
    mac_keys_layout(&k, MAC_KEYS_MOUSE, false); assert(k.mouse_layout);
    mac_keys_layout(&k, MAC_KEYS_CLASSIC, true); assert(!k.mouse_layout);
    mac_keys_event(&k, A, true, false);
    assert(mac_keys_read(&k, 0).lx == -DM_STICK_MAX && mac_keys_read(&k, 0).ly == DM_STICK_MAX);
    assert(!mac_keys_event(&k, 128, true, false));
}

static void movement(void) {
    mac_keyboard k = {0};
    mac_keys_layout(&k, MAC_KEYS_MOUSE, true);
    mac_keys_modifiers(&k, SHIFT, true, false);
    assert(mac_keys_read(&k, 0).buttons == DM_BTN_B);   // Shift also cancels in menus while standing still
    mac_keys_event(&k, W, true, true);
    assert(mac_keys_read(&k, 0).buttons == DM_BTN_B && mac_keys_read(&k, 0).ly == DM_STICK_MAX);
    mac_keys_event(&k, D, true, true);
    mac_keys_event(&k, SPACE, true, true);
    mac_key_report r = mac_keys_read(&k, 0);
    assert(r.lx == 23170 && r.ly == 23170 && r.buttons == (DM_BTN_B | DM_BTN_X));
    mac_keys_event(&k, A, true, true);   // opposing horizontal directions cancel, W stays full
    assert(mac_keys_read(&k, 0).lx == 0 && mac_keys_read(&k, 0).ly == DM_STICK_MAX);
    mac_keys_event(&k, A, false, true);
    mac_keys_modifiers(&k, RIGHT_SHIFT, true, false);
    mac_keys_modifiers(&k, SHIFT, true, false);   // left Shift lifted with right Shift still down
    assert(mac_keys_read(&k, 0).buttons & DM_BTN_B);
    mac_keys_modifiers(&k, RIGHT_SHIFT, false, false);
    mac_keys_event(&k, Z, true, false);
    assert(mac_keys_read(&k, 0).lx == 11585 && mac_keys_read(&k, 0).buttons == DM_BTN_X);
    mac_keys_event(&k, D, false, false);
    assert(mac_keys_read(&k, 0).ly == DM_STICK_MAX / 2);
    mac_keys_modifiers(&k, SHIFT, true, false);
    assert(mac_keys_read(&k, 0).ly == DM_STICK_MAX / 2 && (mac_keys_read(&k, 0).buttons & DM_BTN_B));
    mac_keys_modifiers(&k, COMMAND, true, true);
    mac_keys_modifiers(&k, COMMAND, true, false);   // releasing the mouse-look shortcut does not start sprinting
    assert(!(mac_keys_read(&k, 0).buttons & DM_BTN_B));
    mac_keys_clear(&k);   // focus loss, minimization, text input or controller prompt
    r = mac_keys_read(&k, 0);
    assert(k.mouse_layout && !r.buttons && !r.lx && !r.ly && !r.rx && !r.ry);
}

static void combined_input(void) {
    mac_controls p;
    mac_controls_init(&p);
    mac_keyboard k = {.profile = &p};
    mac_keys_layout(&k, p.preset, false);
    mac_keys_event(&k, E, true, false);
    mac_keys_event(&k, J, true, false);
    mac_keys_event(&k, E, false, false);
    assert(mac_keys_read(&k, 0).buttons == DM_BTN_A);   // releasing one confirm key leaves the other held
    mac_keys_event(&k, UP, true, true);
    assert(!mac_keys_event(&k, UP, true, false));   // a repeat after lifting Shift keeps its original binding
    assert(mac_keys_read(&k, 0).ry == DM_STICK_MAX);
    mac_keys_event(&k, UP, false, false);
    mac_keys_event(&k, RIGHT, true, true);
    assert(mac_keys_read(&k, 0).rx == DM_STICK_MAX);   // Shift-Right still works with plain Right unassigned
    mac_keys_event(&k, RIGHT, false, false);
    mac_keys_event(&k, LEFT, true, false);
    mac_keys_event(&k, ONE, true, false);
    mac_keys_event(&k, LEFT, false, true);
    assert(mac_keys_read(&k, 0).buttons == (DM_BTN_A | DM_BTN_LEFT));

    mouse_look mouse = {.rx = -3700, .ry = 1800};
    mouse_look_click(&mouse, MOUSE_RIGHT, true, false, false, p.clicks);
    mouse_look_click(&mouse, MOUSE_MIDDLE, true, false, false, p.clicks);
    mac_keys_event(&k, J, false, false);
    mac_keys_event(&k, W, true, false);
    mac_keys_event(&k, SPACE, true, false);
    mac_key_report r = mac_keys_read(&k, mouse_look_buttons(&mouse));
    mouse_look_axes(&mouse, k.mouse_layout, &r.rx, &r.ry);
    assert(r.buttons == (DM_BTN_ZL | DM_BTN_LEFT | DM_BTN_X | DM_BTN_ZR));
    assert(r.ly == DM_STICK_MAX && r.rx == -3700 && r.ry == 1800);
}

int main(void) {
    layouts(); movement(); combined_input();
    puts("PASS: Mac keyboard presets, sprint, walking speed, focus reset and simultaneous keyboard/mouse input");
    return 0;
}
