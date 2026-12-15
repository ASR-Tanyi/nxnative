// Mouse look of the Mac front end (front_mac.m; the stick math is kbm_map.h's mouse_look): a click on the game picture takes the pointer, which is hidden and held still
// (CGAssociateMouseAndMouseCursorPosition), and its motion moves the right stick, full at DM_MOUSE_LOOK points per second (default 800; 0 = off, the pointer stays free).
// Esc gives the pointer back, and so do focus loss, minimizing and modal dialogs (front_mac.m kbd_release). The motion comes from a local event monitor (moved and dragged
// events, so it also turns while a button is held), and a 120 Hz main-thread timer turns it into the stick, which comes back to rest a few ticks after the mouse stops.
#pragma once
#import <Cocoa/Cocoa.h>
#include "dm.h"
#include "kbm_map.h"

static int g_look_full;                              // points per second at full push, 0 = off
static int g_look_taken;                             // the pointer is held
static mouse_look g_look;
static double g_look_dx, g_look_dy, g_look_last;     // motion since the last tick, and that tick's time
static int32_t g_look_rx, g_look_ry;                 // the stick now
static NSTimer *g_look_timer;
static void (*g_look_changed)(void);                 // front_mac.m push

static void look_stick(int32_t *rx, int32_t *ry) { *rx = g_look_rx; *ry = g_look_ry; }

static void look_tick(void) {
    double now = NSProcessInfo.processInfo.systemUptime;
    int32_t rx, ry;
    mouse_look_tick(&g_look, g_look_dx, g_look_dy, now - g_look_last, g_look_full, &rx, &ry);
    g_look_dx = g_look_dy = 0; g_look_last = now;
    if (rx != g_look_rx || ry != g_look_ry) { g_look_rx = rx; g_look_ry = ry; g_look_changed(); }
}

// A click on the game while the pointer is free takes it; 1 when this click did (it then presses nothing)
static int look_take(void) {
    if (!g_look_full || g_look_taken) return 0;
    g_look_taken = 1;
    [NSCursor hide];
    CGAssociateMouseAndMouseCursorPosition(false);
    mouse_look_clear(&g_look); g_look_dx = g_look_dy = 0; g_look_last = NSProcessInfo.processInfo.systemUptime;
    g_look_timer = [NSTimer timerWithTimeInterval:1.0 / 120 repeats:YES block:^(NSTimer *t) { (void)t; look_tick(); }];
    [NSRunLoop.mainRunLoop addTimer:g_look_timer forMode:NSRunLoopCommonModes];
    LOG("front end: mouse look: pointer taken (Esc gives it back)");
    return 1;
}

static void look_free(void) {
    if (!g_look_taken) return;
    g_look_taken = 0;
    [g_look_timer invalidate]; g_look_timer = nil;
    CGAssociateMouseAndMouseCursorPosition(true);
    [NSCursor unhide];
    if (g_look_rx || g_look_ry) { g_look_rx = g_look_ry = 0; g_look_changed(); }
}

// Esc while the pointer is held gives it back and goes no further (front_mac.m's key monitor swallows it); 0 for any other key
static int look_esc(NSEvent *e) {
    if (!g_look_taken || e.keyCode != 53) return 0;
    if (e.type == NSEventTypeKeyDown) look_free();
    return 1;
}

static void look_start(const char *env, NSWindow *win, void (*changed)(void)) {
    g_look_full = mouse_look_speed(env); g_look_changed = changed;
    if (!g_look_full) { LOG("front end: mouse look off (DM_MOUSE_LOOK=%s): the mouse pointer stays free", env); return; }
    win.acceptsMouseMovedEvents = YES;
    [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskMouseMoved | NSEventMaskLeftMouseDragged | NSEventMaskRightMouseDragged | NSEventMaskOtherMouseDragged
                                          handler:^NSEvent *(NSEvent *e) {
        if (g_look_taken) { g_look_dx += e.deltaX; g_look_dy += e.deltaY; }
        return e;
    }];
    LOG("front end: mouse look: click the game to take the pointer, Esc gives it back; full right stick at %d points/s (DM_MOUSE_LOOK)", g_look_full);
}
