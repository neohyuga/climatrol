/*
 * The frame: the game's WaitForVBlank loop is replaced by clim_wait_vblank()
 * (a hook placed by tools/emit.py). When the game waits, the frame is drawn line
 * by line, shown, and the VBlank interrupt runs the game's handler, which clears
 * vblank_routine and ends the wait. Phantasy Star II's HBlank handler is a bare `rte`, so no
 * line interrupts are delivered.
 */
#include <stddef.h>
#include <time.h>

#include "backdrop.h"

#include "bus.h"
#include "frame.h"
#include "m68k.h"
#include "slots.h"
#include "sound.h"
#include "speed.h"
#include "vdp.h"
#include "wide.h"
#include "widemap.h"
#include "desc.h"
#include "slotinfo.h"
#include "picture.h"
#include "map.h"
#include "stats.h"
#include "musicscreen.h"
#include "statscreen.h"

#define VBLANK_ROUTINE 0xF62Au         /* vblank_routine = $FFFFF62A */
#define SPIN_PC 0x6B90u                /* WaitForVBlank's `tst.b`: where the interrupted code resumes */

uint32_t frame_pixels[VDP_MAX_W * VDP_MAX_H];
uint64_t frame_count;

static void count_time(void) {
    struct timespec t;
    if (!clock_gettime(CLOCK_MONOTONIC, &t)) clim_stats_tick((uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000);
}

void frame_run(void) {
    static VdpLine line;
    count_time();
    int h = vdp_height(), w = vdp_width();
    int out_w = clim_wide_output_width();
    int hidden = clim_speed_frame_begin();      /* fast forward: the game runs, the picture and the sound do not */
    if (!hidden) {
        clim_wide_update();
        clim_backdrop_frame();
    }
    vdp.in_vblank = 0;
    if (hidden) {
        /* run the game's frame only */
    } else if (!out_w) {
        /* Widescreen off: the same 320-wide (or 256-wide) picture as before. */
        for (int y = 0; y < h; y++) {
            vdp.line = y;
            vdp_render_line(y, &line);
            vdp_compose_line(&line, &frame_pixels[y * VDP_MAX_W], w);
            clim_backdrop_line(&line, y, &frame_pixels[y * VDP_MAX_W], w, 0);
        }
        clim_desc_draw(frame_pixels, VDP_MAX_W, w, h);
        clim_slotinfo_draw(frame_pixels, VDP_MAX_W, w, h);
        clim_picture_draw(frame_pixels, VDP_MAX_W, w, h);
        if (clim_statscreen_holding()) clim_statscreen_draw(frame_pixels, VDP_MAX_W, w, h);
        if (clim_musicscreen_holding()) clim_musicscreen_draw(frame_pixels, VDP_MAX_W, w, h);
        clim_map_draw(frame_pixels, VDP_MAX_W, w, h);
        platform_frame(frame_pixels, w, h);
    } else {
        int planes = clim_wide_use_planes();
        vdp_margin_entry = planes ? clim_widemap_entry : NULL;
        int xoff = (out_w - w) / 2;
        int right = out_w - w - xoff;
        /* The game's sprites are placed from its camera and kept only a little past the 320 view,
         * so the margins show the sprites it submits and the map the widemap reader draws. */
        vdp_view_x0 = planes ? -xoff : 0;
        vdp_view_w = planes ? out_w : w;
        for (int y = 0; y < h; y++) {
            vdp.line = y;
            vdp_render_line(y, &line);
            uint32_t *row = &frame_pixels[y * VDP_MAX_W];
            uint32_t border = vdp_color(line.backdrop);
            for (int x = 0; x < out_w; x++) row[x] = border;
            if (planes) vdp_compose_line(&line, row, out_w);
            else {
                vdp_compose_line(&line, row + xoff, w);
                clim_backdrop_line(&line, y, row, out_w, xoff);
            }
            /* The centre 320 is the game's own picture, menu and all. Only the bars dim, and only while a
             * field window is up, so the map stays put instead of turning black. */
            if (clim_wide_dim_margins()) {
                for (int x = 0; x < out_w; x++) {
                    if (x >= xoff && x < xoff + w) continue;
                    uint32_t p = row[x];
                    unsigned r = ((p >> 16) & 255u) * 2u / 5u;
                    unsigned g = ((p >> 8) & 255u) * 2u / 5u;
                    unsigned b = (p & 255u) * 2u / 5u;
                    row[x] = (p & 0xFF000000u) | (r << 16) | (g << 8) | b;
                }
            }
        }
        (void)right;
        clim_desc_draw(frame_pixels + xoff, VDP_MAX_W, w, h);
        clim_slotinfo_draw(frame_pixels + xoff, VDP_MAX_W, w, h);
        clim_picture_draw(frame_pixels + xoff, VDP_MAX_W, w, h);
        if (clim_statscreen_holding()) clim_statscreen_draw(frame_pixels, VDP_MAX_W, out_w, h);
        if (clim_musicscreen_holding()) clim_musicscreen_draw(frame_pixels, VDP_MAX_W, out_w, h);
        clim_map_draw(frame_pixels, VDP_MAX_W, out_w, h);
        platform_frame(frame_pixels, out_w, h);
    }
    /* The statistics and music screens and the dungeon map take the buttons, and the game goes on behind them: its music
     * is the 68000's work, so a game that stands still is silent. */
    if (!hidden && clim_statscreen_holding()) clim_statscreen_step(bus_pad[0]);
    if (!hidden && clim_musicscreen_holding()) clim_musicscreen_step(bus_pad[0]);
    if (!hidden && clim_map_holding()) clim_map_step(bus_pad[0]);
    if (clim_statscreen_holding() || clim_musicscreen_holding() || clim_map_holding()) bus_pad[0] = 0;
    if (!hidden) {
        clim_wide_note(frame_count);
        frame_count++;
    }

    vdp.in_vblank = 1;
    vdp.line = h;
    if (vdp_vint_enabled()) m68k_interrupt(6, SPIN_PC);
    vdp.in_vblank = 0;

    if (!hidden) {
        const int16_t *audio;
        int n = sound_end_frame(&audio);
        platform_audio(audio, n);
    }
    clim_slots_after_frame(bus_sram_dirty, bus_sram);
}

void clim_wait_vblank(void) {
    if (m68k_ram[VBLANK_ROUTINE]) frame_run();
}

void m68k_stop(uint32_t sr) {
    m68k_set_sr(sr);
    frame_run();
}
