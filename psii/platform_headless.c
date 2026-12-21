/* Headless front end: runs N frames with scripted buttons, writes PPM screenshots.
 *
 *   psii_headless rom.bin [--sram file] [--frames N] [--shot DIR] [--every K]
 *                 [--wide off|16:9|21:9] [--speed 1|2|4]
 *                 [--cheat exp=N] [--cheat mst=N]   N is 1, 2, 3, 4, or 8
 *                 [--music DIR] [--patch FILE] [--mods off]
 *                 [--battle FRAME[:FORMATION]]      force a battle at that frame (pictures only)
 *                 [--press BTN@FRAME+LEN ...]      BTN: up down left right a b c start
 *
 * --mods off ignores --music and --patch. --sram is still the only save flag.
 */
#include "bus.h"
#include "cheats.h"
#include "diag.h"
#include "frame.h"
#include "music.h"
#include "run.h"
#include "sound.h"
#include "wide.h"
#include "speed.h"
#include "modern.h"
#include "m68k.h"
#include "quicksave.h"
#include "sound.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static long max_frames = 600, every = 0;
static const char *shot_dir;
static const char *sram_file;
static const char *music_dir;
static const char *patch_file;
static int mods_off;
static struct { int bit; long at, len; } presses[64];
static int npress;
static long fuzz_seed, fuzz_from;
static long quick_at = -1;                     /* --quicksave FRAME: open the save-anywhere screen */
static long battle_at = -1, battle_formation;   /* --battle FRAME[:FORMATION]: start a battle by hand (for pictures) */

static FILE *wav;
static long wav_samples;
static long peak;

void platform_audio(const int16_t *s, int n) {
    for (int i = 0; i < 2 * n; i++) { long v = s[i] < 0 ? -s[i] : s[i]; if (v > peak) peak = v; }
    if (wav) { fwrite(s, 4, (size_t)n, wav); wav_samples += n; }
}

static void finish_wav(void) {
    fprintf(stderr, "audio peak %ld\n", peak);
    if (!wav) return;
    uint32_t data = (uint32_t)wav_samples * 4, rate = SOUND_RATE, br = SOUND_RATE * 4, riff = 36 + data;
    uint16_t fmt1 = 1, ch = 2, ba = 4, bits = 16; uint32_t fl = 16;
    fseek(wav, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, wav); fwrite(&riff, 4, 1, wav); fwrite("WAVEfmt ", 1, 8, wav); fwrite(&fl, 4, 1, wav);
    fwrite(&fmt1, 2, 1, wav); fwrite(&ch, 2, 1, wav); fwrite(&rate, 4, 1, wav); fwrite(&br, 4, 1, wav);
    fwrite(&ba, 2, 1, wav); fwrite(&bits, 2, 1, wav); fwrite("data", 1, 4, wav); fwrite(&data, 4, 1, wav);
    fclose(wav);
}

void platform_fatal(const char *report) {
    fprintf(stderr, "FATAL: %s\n", report);
}

#ifdef PSII_HEADLESS_MODERN
/* psii_headless_modern: with the Modern menus on and one up, the shot is the picture at 3x with the menu drawn
 * over it by the same code the window uses (a software renderer, no display). */
#include "modern.h"
#include "modern_draw.h"
#include <SDL3/SDL.h>
static int shot_modern(const uint32_t *px, int w, int h, long n) {
    if (!psii_quicksave_active() && !psii_quicksave_banner() && (!psii_modern_on() || psii_modern_shown() <= 0.f)) return 0;
    const int k = 3;
    static SDL_Surface *surf;       /* one renderer for every shot: the font's texture belongs to it */
    static SDL_Renderer *ren;
    if (surf && (surf->w != w * k || surf->h != h * k)) {
        SDL_DestroyRenderer(ren); SDL_DestroySurface(surf); ren = NULL; surf = NULL;
    }
    if (!surf) surf = SDL_CreateSurface(w * k, h * k, SDL_PIXELFORMAT_ARGB8888);
    if (!surf) return 0;
    for (int y = 0; y < h * k; y++) {
        uint32_t *row = (uint32_t *)((uint8_t *)surf->pixels + (size_t)y * (size_t)surf->pitch);
        for (int x = 0; x < w * k; x++) row[x] = px[(y / k) * VDP_MAX_W + x / k] | 0xFF000000u;
    }
    if (!ren) ren = SDL_CreateSoftwareRenderer(surf);
    if (!ren) return 0;
    SDL_FRect game = {0.f, 0.f, (float)(w * k), (float)(h * k)};
    psii_modern_draw(ren, &game);
    SDL_RenderPresent(ren);
    char path[512];
    snprintf(path, sizeof path, "%s/f%05ld.ppm", shot_dir, n);
    FILE *f = fopen(path, "wb");
    if (f) {
        fprintf(f, "P6\n%d %d\n255\n", w * k, h * k);
        for (int y = 0; y < h * k; y++) {
            const uint32_t *row = (const uint32_t *)((const uint8_t *)surf->pixels + (size_t)y * (size_t)surf->pitch);
            for (int x = 0; x < w * k; x++) { fputc(row[x] >> 16 & 255, f); fputc(row[x] >> 8 & 255, f); fputc(row[x] & 255, f); }
        }
        fclose(f);
    }
    return 1;
}
#endif

static void shot(const uint32_t *px, int w, int h, long n) {
    char path[512];
#ifdef PSII_HEADLESS_MODERN
    if (shot_modern(px, w, h, n)) return;
#endif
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
        fprintf(stderr, "game frames %llu, sound driver ticks %llu\n", psii_speed_game_frames(), (unsigned long long)sound_ticks);
        psii_save_sram(sram_file);
        finish_wav();
        exit(0);
    }
    if (n == quick_at) psii_quicksave_open();
    if (n == battle_at) {                      /* Enemy_formation $CB00, Game_mode_index $F600 = GameModeID_Battle */
        m68k_ram[0xCB00] = (uint8_t)(battle_formation >> 8);
        m68k_ram[0xCB01] = (uint8_t)battle_formation;
        m68k_ram[0xF600] = 0x14;
    }
    uint8_t pad = 0;
    for (int i = 0; i < npress; i++)
        if (n + 1 >= presses[i].at && n + 1 < presses[i].at + presses[i].len) pad |= (uint8_t)presses[i].bit;
    if (fuzz_seed && n + 1 >= fuzz_from) {          /* random buttons, changed every 12 frames */
        static uint32_t r; static uint8_t held;
        if (!r) r = (uint32_t)fuzz_seed;
        if (n % 12 == 0) {
            r = r * 1664525u + 1013904223u;
            held = (uint8_t)(1 << (r >> 24 & 7));
            if ((r >> 20 & 3) == 0) held = 0;
        }
        pad |= held;
    }
    bus_pad[0] = pad;
}

int main(int argc, char **argv) {
    const char *rom = NULL;
    static const char *names[] = {"up", "down", "left", "right", "a", "b", "c", "start"};
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) max_frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot_dir = argv[++i];
        else if (!strcmp(argv[i], "--every") && i + 1 < argc) every = atol(argv[++i]);
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) { wav = fopen(argv[++i], "wb"); if (wav) { char z[44] = {0}; fwrite(z, 1, 44, wav); } }
        else if (!strcmp(argv[i], "--quicksave") && i + 1 < argc) quick_at = atol(argv[++i]);
        else if (!strcmp(argv[i], "--battle") && i + 1 < argc) {
            char *end = NULL;
            battle_at = strtol(argv[++i], &end, 10);
            if (end && *end == ':') battle_formation = strtol(end + 1, NULL, 10);
        }
        else if (!strcmp(argv[i], "--fuzz") && i + 2 < argc) { fuzz_seed = atol(argv[++i]); fuzz_from = atol(argv[++i]); }
        else if (!strcmp(argv[i], "--sram") && i + 1 < argc) sram_file = argv[++i];
        else if (!strcmp(argv[i], "--music") && i + 1 < argc) music_dir = argv[++i];
        else if (!strcmp(argv[i], "--patch") && i + 1 < argc) patch_file = argv[++i];
        else if (!strcmp(argv[i], "--mods") && i + 1 < argc) {
            const char *s = argv[++i];
            if (strcmp(s, "off")) {
                fprintf(stderr, "mods is off\n");
                return 2;
            }
            mods_off = 1;
        }
        else if (!strcmp(argv[i], "--cheat") && i + 1 < argc) {
            const char *s = argv[++i];
            char *end = NULL;
            const char *num = NULL;
            int (*set)(int) = NULL;
            if (!strncmp(s, "exp=", 4)) { num = s + 4; set = psii_cheat_set_exp; }
            else if (!strncmp(s, "mst=", 4)) { num = s + 4; set = psii_cheat_set_mst; }
            long n = num ? strtol(num, &end, 10) : 0;
            if (!set || !num || !num[0] || !end || *end || !set((int)n)) {
                fprintf(stderr, "cheat is exp=N or mst=N, with N one of 1, 2, 3, 4, 8\n");
                return 2;
            }
        }
        else if (!strcmp(argv[i], "--menus") && i + 1 < argc) {
            const char *m = argv[++i];
            if (strcmp(m, "modern") && strcmp(m, "original")) {
                fprintf(stderr, "menus is modern or original\n");
                return 2;
            }
            psii_modern_set(!strcmp(m, "modern"));
        }
        else if (!strcmp(argv[i], "--speed") && i + 1 < argc) {
            int v = atoi(argv[++i]);
            if (v != 1 && v != 2 && v != 4) {
                fprintf(stderr, "speed is 1, 2, or 4\n");
                return 2;
            }
            psii_speed_set(v);
        }
        else if (!strcmp(argv[i], "--wide") && i + 1 < argc) {
            const char *s = argv[++i];
            int m = PSII_WIDE_OFF;
            if (!strcmp(s, "16:9")) m = PSII_WIDE_16_9;
            else if (!strcmp(s, "21:9")) m = PSII_WIDE_21_9;
            else if (strcmp(s, "off")) {
                fprintf(stderr, "wide is off, 16:9, or 21:9\n");
                return 2;
            }
            psii_wide_set(m);
        }
        else if (!strcmp(argv[i], "--press") && i + 1 < argc && npress < 64) {
            char b[16]; long at, len;
            if (sscanf(argv[++i], "%15[a-z]@%ld+%ld", b, &at, &len) == 3)
                for (int k = 0; k < 8; k++) if (!strcmp(b, names[k])) {
                    presses[npress].bit = 1 << k; presses[npress].at = at; presses[npress].len = len; npress++;
                }
        } else rom = argv[i];
    }
    if (!rom) {
        fprintf(stderr, "usage: psii_headless rom.bin [--wide off|16:9|21:9] [--speed 1|2|4] [--cheat exp=N] [--cheat mst=N] [--music DIR] [--patch FILE] [--mods off] [options]\n");
        return 2;
    }
    if (mods_off) {
        psii_music_set_folder(NULL);
        psii_load_set_patch(NULL);
    } else {
        psii_music_set_folder(music_dir);
        psii_load_set_patch(patch_file);
    }
    if (!psii_load(rom, sram_file)) return 1;
    psii_run();
    return 0;
}
