#include "wide.h"
#include "m68k.h"
#include "vdp.h"
#include "widemap.h"

#include <stdio.h>
#include <stdlib.h>

/* game_screen is a byte. The others are big-endian words. */
#define SCREEN_ADDR  0xF600u
#define PAUSED_ADDR  0xF63Au
#define WINDOW_ADDR  0xDE10u
#define ACTIVE_ADDR  0xCD10u
#define DEMO_ADDR    0xF750u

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

static int quiet_frames, shown;

/* Is the map in RAM the one on the screen? Compare a plane's name table with the map reader at a grid of
 * points of the 320 view. *seen counts the points where either has a tile, *same those where they agree.
 * Plane B (the background) is asked first: the game draws its windows into plane A, so a large menu would
 * look like another picture there. Plane A is used only when B is a fixed picture and cannot be compared. */
void clim_wide_compare_map(int *same, int *seen) {
    *same = *seen = 0;
    for (int plane = 1; plane >= 0 && !*seen; plane--)
        for (int y = 4; y < vdp_height(); y += 16)
            for (int x = 4; x < 320; x += 16) {
                int px, py;
                vdp_plane_xy(plane, x, y, &px, &py);
                int map = clim_widemap_entry(plane, x, y, px, py);
                if (map < 0) continue;
                int drawn = vdp_plane_entry(plane, px, py);
                if (!(map & 0x7FF) && !(drawn & 0x7FF)) continue;
                ++*seen;
                if (map == drawn) ++*same;
            }
}

void clim_wide_update(void) {
    int quiet = clim_wide_quiet_for(mode, vdp_width(), word_at(PAUSED_ADDR),
                                    word_at(ACTIVE_ADDR), word_at(DEMO_ADDR));
    if (!quiet) quiet_frames = 0;
    else if (quiet_frames < CLIM_WIDE_SETTLE) quiet_frames++;
    int same = 0, seen = 0;
    if (quiet_frames >= CLIM_WIDE_SETTLE) clim_wide_compare_map(&same, &seen);
    shown = clim_wide_shows_for(m68k_ram[SCREEN_ADDR], shown, same, seen);
}

int clim_wide_use_planes(void) {
    return shown;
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
