#include "wide.h"
#include "m68k.h"
#include "vdp.h"

#include <stdio.h>
#include <stdlib.h>

/* game_screen is a byte. The other four are big-endian words. */
#define SCREEN_ADDR  0xF600u
#define PAUSED_ADDR  0xF63Au
#define WINDOW_ADDR  0xDE10u
#define ACTIVE_ADDR  0xCD10u
#define DEMO_ADDR    0xF750u
#define OPENED_ADDR  0xDE04u   /* Windows_opened_num */

static int mode;
static int log_on = -1;

void clim_wide_set(int m) {
    if (m != CLIM_WIDE_16_9 && m != CLIM_WIDE_21_9) m = CLIM_WIDE_OFF;
    mode = m;
}

int clim_wide_get(void) { return mode; }

static unsigned word_at(unsigned addr) {
    return (unsigned)m68k_ram[addr] << 8 | m68k_ram[addr + 1];
}

static int raw_planes(void) {
    return clim_wide_planes_for(mode, vdp_width(), m68k_ram[SCREEN_ADDR],
                                word_at(PAUSED_ADDR), word_at(WINDOW_ADDR),
                                word_at(ACTIVE_ADDR), word_at(DEMO_ADDR), word_at(OPENED_ADDR));
}

static int clear_frames, stable, dim_hold;

static int raw_dim(void) {
    return clim_wide_dim_for(mode, vdp_width(), m68k_ram[SCREEN_ADDR],
                             word_at(PAUSED_ADDR), word_at(WINDOW_ADDR),
                             word_at(ACTIVE_ADDR), word_at(DEMO_ADDR), word_at(OPENED_ADDR));
}

void clim_wide_update(void) {
    if (raw_planes()) {
        if (clear_frames < 1000) clear_frames++;
    } else {
        clear_frames = 0;
    }
    stable = clear_frames >= CLIM_WIDE_SETTLE;
    /* A menu that closes for one frame, between two of the game's windows, would otherwise flash the bars
     * at full brightness. Hold the dim for the same settle the bars already use. */
    if (stable && raw_dim()) dim_hold = CLIM_WIDE_SETTLE;
    else if (dim_hold > 0) dim_hold--;
}

int clim_wide_use_planes(void) {
    return stable;
}

int clim_wide_dim_margins(void) {
    return stable && dim_hold > 0;
}

int clim_wide_output_width(void) {
    if (mode != CLIM_WIDE_16_9 && mode != CLIM_WIDE_21_9) return 0;
    if (vdp_width() != 320) return 0;
    return mode == CLIM_WIDE_21_9 ? 532 : 400;
}

void clim_wide_note(unsigned long long frame) {
    if (log_on < 0) {
        const char *e = getenv("CLIM_WIDE_LOG");
        log_on = e && e[0] == '1';
    }
    if (!log_on || frame % 120) return;
    fprintf(stderr, "wide: frame %llu screen %u paused %u window %u active %u demo %u planes %d out %d\n",
            frame, (unsigned)m68k_ram[SCREEN_ADDR], word_at(PAUSED_ADDR), word_at(WINDOW_ADDR),
            word_at(ACTIVE_ADDR), word_at(DEMO_ADDR), clim_wide_use_planes(), clim_wide_output_width());
}

/* Sprite culling for the margins. Active only while a widescreen frame shows the field. */
#define OBJ_X_POS      0x0Au   /* x_pos(a0) */
#define OBJ_RENDER     0x02u   /* render_flags(a0) */
#define CAM_X_BG_ADDR  0xF71Eu
#define MAX_X_ADDR     0xF722u
#define MAP_FLAGS_ADDR 0xF712u

static int cull_active(void) {
    return clim_wide_output_width() && clim_wide_use_planes();
}

uint32_t clim_cull_lo(void) {
    if (!cull_active()) return 0x40;
    int xoff = (clim_wide_output_width() - 320) / 2;
    int lo = 0x80 - xoff - 32;
    return lo > 0 ? (uint32_t)lo : 0;
}

uint32_t clim_cull_hi(void) {
    if (!cull_active()) return 0x1E0;
    int right = (clim_wide_output_width() - 320) / 2;
    return 0x1E0u + (uint32_t)right;
}

void clim_cull_x(void) {
    if (!cull_active()) return;
    unsigned a0 = m68k.a[0] & 0xFFFFu;
    if (m68k_ram[a0 + OBJ_RENDER] & 0x10) return;          /* fixed to the screen: d0 is already a screen position */
    int x = (int)word_at(a0 + OBJ_X_POS);
    int cam = (int)word_at(CAM_X_BG_ADDR);
    int max = (int)word_at(MAX_X_ADDR);
    int d = clim_cull_screen_x(x, cam, max, word_at(MAP_FLAGS_ADDR) == 0);
    m68k.d[0] = (m68k.d[0] & 0xFFFF0000u) | (uint32_t)d;
}
