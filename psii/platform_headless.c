/* Headless front end: runs N frames with scripted buttons, writes PPM screenshots.
 *
 *   psii_headless rom.bin [--sram file] [--frames N] [--shot DIR] [--every K]
 *                 [--press BTN@FRAME+LEN ...]      BTN: up down left right a b c start
 */
#include "bus.h"
#include "diag.h"
#include "frame.h"
#include "run.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static long max_frames = 600, every = 0;
static const char *shot_dir;
static const char *sram_file;
static struct { int bit; long at, len; } presses[64];
static int npress;

void platform_fatal(const char *report) {
    fprintf(stderr, "FATAL: %s\n", report);
}

static void shot(const uint32_t *px, int w, int h, long n) {
    char path[512];
    snprintf(path, sizeof path, "%s/f%05ld.ppm", shot_dir, n);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint32_t p = px[y * VDP_MAX_W + x];
            fputc(p >> 16 & 255, f); fputc(p >> 8 & 255, f); fputc(p & 255, f);
        }
    fclose(f);
}

void platform_frame(const uint32_t *px, int w, int h) {
    long n = (long)frame_count;
    if (shot_dir && ((every && n % every == 0) || n + 1 == max_frames)) shot(px, w, h, n);
    if (n + 1 >= max_frames) {
        fprintf(stderr, "stopped after %ld frames\n", max_frames);
        psii_save_sram(sram_file);
        exit(0);
    }
    uint8_t pad = 0;
    for (int i = 0; i < npress; i++)
        if (n + 1 >= presses[i].at && n + 1 < presses[i].at + presses[i].len) pad |= (uint8_t)presses[i].bit;
    bus_pad[0] = pad;
}

int main(int argc, char **argv) {
    const char *rom = NULL;
    static const char *names[] = {"up", "down", "left", "right", "a", "b", "c", "start"};
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) max_frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot_dir = argv[++i];
        else if (!strcmp(argv[i], "--every") && i + 1 < argc) every = atol(argv[++i]);
        else if (!strcmp(argv[i], "--sram") && i + 1 < argc) sram_file = argv[++i];
        else if (!strcmp(argv[i], "--press") && i + 1 < argc && npress < 64) {
            char b[16]; long at, len;
            if (sscanf(argv[++i], "%15[a-z]@%ld+%ld", b, &at, &len) == 3)
                for (int k = 0; k < 8; k++) if (!strcmp(b, names[k])) {
                    presses[npress].bit = 1 << k; presses[npress].at = at; presses[npress].len = len; npress++;
                }
        } else rom = argv[i];
    }
    if (!rom) { fprintf(stderr, "usage: psii_headless rom.bin [options]\n"); return 2; }
    if (!psii_load(rom, sram_file)) return 1;
    psii_run();
    return 0;
}
