#ifndef PSII_WIDE_H
#define PSII_WIDE_H

#include <stdint.h>

/* Widescreen is a presentation choice. The game still runs a 320-wide picture.
 * Off keeps the VDP's own width. 16:9 presents 400. 21:9 presents 532. */
enum { PSII_WIDE_OFF = 0, PSII_WIDE_16_9 = 1, PSII_WIDE_21_9 = 2 };

void psii_wide_set(int mode);
int  psii_wide_get(void);

/* 0 when widescreen is off or the VDP is not the usual 320-wide mode.
 * Otherwise 400 or 532, the width frame_run presents. */
int psii_wide_output_width(void);

/* PSII_WIDE_LOG=1: one line every two seconds about which screen is wide. */
void psii_wide_note(unsigned long long frame);

/* 1 when this frame's extra columns should come from the planes.
 * Field (Level) screens only, and not while a window, the pause flag,
 * or a scripted scene is up. Those stay a centred 320 with a border. */
int psii_wide_use_planes(void);

/* Once per frame, before it is drawn: decide whether the bars are on. Turning them off is immediate. Turning
 * them on waits until the conditions below have held for PSII_WIDE_SETTLE frames, because the game opens and
 * closes its windows with single frames in between where everything reads clear, and the field would flash in
 * the bars. */
#define PSII_WIDE_SETTLE 8
void psii_wide_update(void);

/* The same decision, with the values passed in, so a test can call it
 * without a running game. screen is game_screen. The other words are
 * paused_flag, window_queue (a request not yet handled), window_active_flag, demo_flag, and
 * Windows_opened_num (the windows now on the screen: the one that lasts while a menu is up). */
static inline int psii_wide_planes_for(int mode, int vdp_w, unsigned screen,
                                      unsigned paused, unsigned window_index,
                                      unsigned window_active, unsigned demo,
                                      unsigned opened) {
    if (mode != PSII_WIDE_16_9 && mode != PSII_WIDE_21_9) return 0;
    if (vdp_w != 320) return 0;
    if (screen != 0x0Cu) return 0;   /* Level. A Building (0x10) is a small room: its map RAM beyond the room holds the last town. */
    if (paused || window_index || window_active || demo || opened) return 0;
    return 1;
}

/* RunObject's sprite culling (the hook and the two compares in loc_3E4, see HOOKS and IMM_OVERRIDES in
 * tools/emit.py). The game keeps an object whose sprite x (screen x + $80) is above psii_cull_lo() and below
 * psii_cull_hi(): $40 and $1E0 as shipped, which is 64 pixels left and 32 right of a 320 screen. In a widescreen
 * frame that shows the field these follow the margins; psii_cull_x() first turns d0 into a signed distance from
 * the camera, because the shipped code drops an object as soon as it is left of the camera. */
uint32_t psii_cull_lo(void);
uint32_t psii_cull_hi(void);
void psii_cull_x(void);

#endif
