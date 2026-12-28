#ifndef CLIM_WIDE_H
#define CLIM_WIDE_H

#include <stdint.h>

/* Widescreen is a presentation choice. The game still runs a 320-wide picture.
 * Off keeps the VDP's own width. 16:9 presents 400. 21:9 presents 532. */
enum { CLIM_WIDE_OFF = 0, CLIM_WIDE_16_9 = 1, CLIM_WIDE_21_9 = 2 };

void clim_wide_set(int mode);
int  clim_wide_get(void);

/* 0 when widescreen is off or the VDP is not the usual 320-wide mode.
 * Otherwise 400 or 532, the width frame_run presents. */
int clim_wide_output_width(void);

/* CLIM_WIDE_LOG=1: one line every two seconds about which screen is wide. */
void clim_wide_note(unsigned long long frame);

/* 1 when this frame's extra columns should come from the planes: the 320 view is showing the field's map
 * (see clim_wide_update). A window leaves the map in the bars, at full brightness. */
int clim_wide_use_planes(void);

/* How well the screen matches the map in RAM: *seen points of the 320 view compared, *same agreeing. */
void clim_wide_compare_map(int *same, int *seen);

/* Once per frame, before it is drawn: decide whether the bars are on. They follow the picture, not only the
 * game's screen number, which changes while the old picture is still fading out and before the new one is
 * drawn. They are on while the name table matches the map in RAM: they come on only on a field (Level)
 * screen, and stay on through the fade that leaves it. A pause or demo turns them off at once, and they wait
 * CLIM_WIDE_SETTLE frames after it, so a one-frame gap does not flash them. A text box does not turn them
 * off: the map behind it is the same map. */
#define CLIM_WIDE_SETTLE 8
void clim_wide_update(void);

/* The same decision, with the values passed in, so a test can call it
 * without a running game. screen is game_screen. The other words are
 * paused_flag, window_queue (a request not yet handled), window_active_flag, demo_flag, and
 * Windows_opened_num (the windows now on the screen). A window or a running text script does not turn the
 * bars off. */
static inline int clim_wide_planes_for(int mode, int vdp_w, unsigned screen,
                                      unsigned paused, unsigned window_index,
                                      unsigned window_active, unsigned demo,
                                      unsigned opened) {
    (void)window_index;
    (void)window_active;
    (void)opened;
    if (mode != CLIM_WIDE_16_9 && mode != CLIM_WIDE_21_9) return 0;
    if (vdp_w != 320) return 0;
    if (screen != 0x0Cu) return 0;   /* Level. A Building (0x10) is a small room: its map RAM beyond the room holds the last town. */
    if (paused || demo) return 0;
    return 1;
}

/* 1 when nothing but the screen itself decides: widescreen on, a 320 picture, no pause or demo. */
static inline int clim_wide_quiet_for(int mode, int vdp_w, unsigned paused,
                                      unsigned window_active, unsigned demo) {
    return clim_wide_planes_for(mode, vdp_w, 0x0Cu, paused, 0, window_active, demo, 0);
}

/* Whether the bars are on this frame. seen and same are the points of the 320 view compared with the map
 * reader and those that agree (both 0 when not quiet). shown is last frame's answer. Nine in ten must
 * agree: a shop or an empty plane does not, and a door opening still does. Only a Level (0x0C) screen turns
 * them on; a Building's (0x10) map RAM beyond a room holds the last town. */
static inline int clim_wide_shows_for(unsigned screen, int shown, int same, int seen) {
    if (!seen || same * 10 < seen * 9) return 0;
    return screen == 0x0Cu || shown;
}

/* RunObject's sprite culling (the hook and the two compares in loc_3E4, see HOOKS and IMM_OVERRIDES in
 * tools/emit.py). The game keeps an object whose sprite x (screen x + $80) is above clim_cull_lo() and below
 * clim_cull_hi(): $40 and $1E0 as shipped, which is 64 pixels left and 32 right of a 320 screen. In a widescreen
 * frame that shows the field these follow the margins; clim_cull_x() first turns d0 into a signed distance from
 * the camera, because the shipped code drops an object as soon as it is left of the camera.
 * A fan translation whose bytes at those hooks do not match falls back to the game's own culling, so sprites
 * are not widened. That stays until a real patch needs it. */
uint32_t clim_cull_lo(void);
uint32_t clim_cull_hi(void);
void clim_cull_x(void);

/* Screen x (the value the game compares), from an object x, the camera, and the map's wrap width.
 * wraps is the map-flags word being 0. An object 48 pixels left of the camera is 0x80-48. */
static inline int clim_cull_screen_x(int obj_x, int cam, int max_x, int wraps) {
    int d = obj_x - cam;
    if (wraps && max_x > 0) {
        if (d > max_x / 2) d -= max_x;
        else if (d < -max_x / 2) d += max_x;
    }
    d += 0x80;
    if (d < 0) return 0;
    return d & 0xFFFF;
}

#endif
