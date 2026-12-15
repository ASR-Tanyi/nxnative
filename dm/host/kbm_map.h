// Keyboard + mouse map of the Mac front end (front_mac.m), which it uses in place of input_map.h's key_map_default:
//   E = A, Shift = B, Space = X, left click = Y, F = LS (left stick press), C = RS (right stick press), Q = L, R = R, middle click = ZL, right click = ZR, Tab = +, T = −,
//   WASD = left stick, Z held = slow walk (input_map.h IM_SLOW: the left stick part way), 1 2 3 X = D-pad left, up, right, down.
// DM_KEYMAP moves a function to another key as before (input_map.h; "Slow" names the slow-walk key).
// DM_MOUSE_MAP=<name>=<button>,... moves a function to a mouse button: LMB, RMB, MMB, MB4, MB5 (NSEvent.buttonNumber 0..4), or "none" to leave it unbound.
// <name> is a DM_KEYMAP name, or Touch: that button is one finger on the touchscreen where it is pressed and dragged, or Pinch: that finger and a second one mirrored
// across the picture centre (front_mac.m touchMouse). One button holds one function, as one key does.
// Mouse look (front_mac_look.h): a click on the game takes the pointer, and its motion is the right stick (up when it moves up), at full push from DM_MOUSE_LOOK
// points per second (default KBM_LOOK_FULL; 0 = off, the pointer stays free); Esc gives the pointer back.
// Pure C, so t_kbm_map.c tests it without AppKit.
#pragma once
#include <stdlib.h>
#include "input_map.h"

enum { KBM_MOUSE_N = 5 };   // mouse buttons by NSEvent.buttonNumber: left, right, middle, 4, 5
#define KBM_TOUCH IM_N          // the mouse function Touch: one finger on the touchscreen (front.h dm_touch_set), not a pad function
#define KBM_PINCH (IM_N + 1)    // the mouse function Pinch: two fingers, the second mirrored across the picture centre

typedef struct { int8_t fn[KBM_MOUSE_N]; } mouse_map;                     // function of each button, -1 = none
typedef struct { uint8_t fn[KBM_MOUSE_N]; uint32_t held; } mouse_state;   // per-button pressed function + 1 (0 = released), and the ORed held functions, as key_state

static const char *const kbm_mouse_names[KBM_MOUSE_N] = {"LMB", "RMB", "MMB", "MB4", "MB5"};

static inline void kbm_keys_default(key_map *m) {
    memset(m->fn, -1, sizeof m->fn);
    static const struct { uint8_t code; int8_t fn; } d[] = {
        {14, 0}, {56, 1}, {60, 1}, {49, 2},                           // E -> A, Shift (left and right) -> B, Space -> X
        {3, 4}, {8, 5},                                               // F C -> LS RS
        {12, 6}, {15, 7},                                             // Q R -> L R
        {48, 10}, {17, 11},                                           // Tab T -> Plus Minus
        {18, 12}, {19, 13}, {20, 14}, {7, 15},                        // 1 2 3 X -> D-pad Left Up Right Down
        {13, IM_LUP}, {1, IM_LDOWN}, {0, IM_LLEFT}, {2, IM_LRIGHT},   // W S A D -> left stick
        {6, IM_SLOW},                                                 // Z -> slow walk
    };
    for (size_t i = 0; i < sizeof d / sizeof *d; i++) m->fn[d[i].code] = d[i].fn;
}

static inline void mouse_map_default(mouse_map *m) {
    memset(m->fn, -1, sizeof m->fn);
    m->fn[0] = 3; m->fn[1] = 9; m->fn[2] = 8;   // left click Y, right click ZR, middle click ZL
}

static inline int kbm_fn_name(const char *s, size_t n) {
    if (n == 5 && !strncasecmp(s, "Touch", 5)) return KBM_TOUCH;
    if (n == 5 && !strncasecmp(s, "Pinch", 5)) return KBM_PINCH;
    return im_name(s, n);
}

static inline int kbm_mouse_one(void *ctx, int f, const char *v, size_t n) {
    mouse_map *m = (mouse_map *)ctx;
    int b = -1;
    if (!(n == 4 && !strncasecmp(v, "none", 4))) {
        for (int i = 0; i < KBM_MOUSE_N; i++) if (strlen(kbm_mouse_names[i]) == n && !strncasecmp(v, kbm_mouse_names[i], n)) b = i;
        if (b < 0) return 0;
    }
    for (int i = 0; i < KBM_MOUSE_N; i++) if (m->fn[i] == f) m->fn[i] = -1;   // the function leaves its old button; the target's old function is left unbound
    if (b >= 0) m->fn[b] = (int8_t)f;
    return 1;
}

// DM_MOUSE_MAP; returns the count of malformed entries, each logged with [RED] and left out
static inline int mouse_map_parse(mouse_map *m, const char *spec) { return im_parse(spec, kbm_fn_name, kbm_mouse_one, m, 1); }

static inline int mouse_map_fn(const mouse_map *m, long button) { return button >= 0 && button < KBM_MOUSE_N ? m->fn[button] : -1; }

static inline void mouse_state_clear(mouse_state *s) { memset(s, 0, sizeof *s); }

// One button down or up; returns 1 when it changed a held function (a Touch or Pinch button is the caller's, an unmapped one nothing)
static inline int mouse_state_event(mouse_state *s, const mouse_map *m, long button, int down) {
    if (button < 0 || button >= KBM_MOUSE_N) return 0;
    if (!down) {
        if (!s->fn[button]) return 0;
        s->fn[button] = 0;
    } else {
        int f = mouse_map_fn(m, button);
        if (s->fn[button] || f < 0 || f >= IM_N) return 0;
        s->fn[button] = (uint8_t)(f + 1);
    }
    uint32_t held = 0;
    for (int i = 0; i < KBM_MOUSE_N; i++) if (s->fn[i]) held |= 1u << (s->fn[i] - 1);
    s->held = held;
    return 1;
}

// ---- Mouse look ----
enum { KBM_LOOK_FULL = 800, KBM_LOOK_TICKS = 3 };   // full push at 800 points/s (Biwa's); the speed is taken over the last 3 ticks of front_mac_look.h's 120 Hz timer
typedef struct { double dx[KBM_LOOK_TICKS], dy[KBM_LOOK_TICKS], dt[KBM_LOOK_TICKS]; int i; } mouse_look;

static inline int mouse_look_speed(const char *env) {   // DM_MOUSE_LOOK: points per second at full push; unset or empty = the default, 0 or not a number = off
    if (!env || !*env) return KBM_LOOK_FULL;
    int v = atoi(env);
    return v > 0 ? v : 0;
}

static inline void mouse_look_clear(mouse_look *l) { memset(l, 0, sizeof *l); }

// One tick: the pointer moved (dx, dy) points (AppKit's deltas, y down) in dt seconds. The stick (y up) is the speed over the last ticks, full at full points/s
static inline void mouse_look_tick(mouse_look *l, double dx, double dy, double dt, int full, int32_t *rx, int32_t *ry) {
    l->dx[l->i] = dx; l->dy[l->i] = dy; l->dt[l->i] = dt > 0 ? dt : 0;
    l->i = (l->i + 1) % KBM_LOOK_TICKS;
    double sx = 0, sy = 0, st = 0;
    for (int k = 0; k < KBM_LOOK_TICKS; k++) { sx += l->dx[k]; sy += l->dy[k]; st += l->dt[k]; }
    *rx = *ry = 0;
    if (st <= 0 || full <= 0) return;
    double vx = sx / st / full, vy = -sy / st / full;
    *rx = (int32_t)((vx > 1 ? 1 : vx < -1 ? -1 : vx) * DM_STICK_MAX);
    *ry = (int32_t)((vy > 1 ? 1 : vy < -1 ? -1 : vy) * DM_STICK_MAX);
}

static inline int32_t kbm_stick_add(int32_t a, int32_t b) {   // two sources of one stick axis (keys and mouse look), kept on the stick
    int64_t s = (int64_t)a + b;
    return (int32_t)(s > DM_STICK_MAX ? DM_STICK_MAX : s < -DM_STICK_MAX ? -DM_STICK_MAX : s);
}
