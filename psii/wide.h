#ifndef PSII_WIDE_H
#define PSII_WIDE_H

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
 * Field and building screens only, and not while a window, the pause flag,
 * or a scripted scene is up. Those stay a centred 320 with a border. */
int psii_wide_use_planes(void);

/* The same decision, with the values passed in, so a test can call it
 * without a running game. screen is game_screen. The other words are
 * paused_flag, window_index, window_active_flag, and demo_flag. */
static inline int psii_wide_planes_for(int mode, int vdp_w, unsigned screen,
                                      unsigned paused, unsigned window_index,
                                      unsigned window_active, unsigned demo) {
    if (mode != PSII_WIDE_16_9 && mode != PSII_WIDE_21_9) return 0;
    if (vdp_w != 320) return 0;
    if (screen != 0x0Cu && screen != 0x10u) return 0;   /* Level, Building */
    if (paused || window_index || window_active || demo) return 0;
    return 1;
}

#endif
