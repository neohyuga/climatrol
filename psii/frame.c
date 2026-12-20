/*
 * The frame: the game's WaitForVBlank loop is replaced by psii_wait_vblank()
 * (a hook placed by tools/emit.py). When the game waits, the frame is drawn line
 * by line, shown, and the VBlank interrupt runs the game's handler, which clears
 * vblank_routine and ends the wait. PSII's HBlank handler is a bare `rte`, so no
 * line interrupts are delivered.
 */
#include "cheats.h"
#include "frame.h"
#include "m68k.h"
#include "sound.h"
#include "vdp.h"
#include "wide.h"

#define VBLANK_ROUTINE 0xF62Au         /* vblank_routine = $FFFFF62A */
#define SPIN_PC 0x6B90u                /* WaitForVBlank's `tst.b`: where the interrupted code resumes */

uint32_t frame_pixels[VDP_MAX_W * VDP_MAX_H];
uint64_t frame_count;

void frame_run(void) {
    static VdpLine line;
    int h = vdp_height(), w = vdp_width();
    int out_w = psii_wide_output_width();
    vdp.in_vblank = 0;
    if (!out_w) {
        /* Widescreen off: the same 320-wide (or 256-wide) picture as before. */
        for (int y = 0; y < h; y++) {
            vdp.line = y;
            vdp_render_line(y, &line);
            vdp_compose_line(&line, &frame_pixels[y * VDP_MAX_W], w);
        }
        platform_frame(frame_pixels, w, h);
    } else {
        int planes = psii_wide_use_planes();
        int xoff = (out_w - w) / 2;
        int right = out_w - w - xoff;
        /* The centre is rendered at the normal view, so sprite limits stay put. */
        vdp_view_x0 = 0;
        vdp_view_w = w;
        for (int y = 0; y < h; y++) {
            vdp.line = y;
            vdp_render_line(y, &line);
            uint32_t *row = &frame_pixels[y * VDP_MAX_W];
            uint32_t border = vdp_color(line.backdrop);
            for (int x = 0; x < out_w; x++) row[x] = border;
            vdp_compose_line(&line, row + xoff, w);
            if (planes) {
                if (xoff > 0) vdp_render_plane_span(y, -xoff, xoff, row);
                if (right > 0) vdp_render_plane_span(y, w, right, row + xoff + w);
            }
        }
        platform_frame(frame_pixels, out_w, h);
    }
    psii_wide_note(frame_count);
    frame_count++;

    vdp.in_vblank = 1;
    vdp.line = h;
    if (vdp_vint_enabled()) m68k_interrupt(6, SPIN_PC);
    vdp.in_vblank = 0;

    const int16_t *audio;
    int n = sound_end_frame(&audio);
    platform_audio(audio, n);
    psii_cheat_apply();
}

void psii_wait_vblank(void) {
    if (m68k_ram[VBLANK_ROUTINE]) frame_run();
}

void m68k_stop(uint32_t sr) {
    m68k_set_sr(sr);
    frame_run();
}
