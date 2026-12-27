/* Headless front end: runs N frames with scripted buttons, writes PPM screenshots.
 *
 *   climatrol_headless rom.bin [--sram file] [--frames N] [--shot DIR] [--every K]
 *                 [--wide off|16:9|21:9] [--speed 1|2|4] [--music DIR] [--battle-detail]
 *                 [--battle FRAME[:FORMATION]]      force a battle at that frame (pictures only)
 *                 [--ram FRAME:FILE ...]             write the 64 KB of work RAM at that frame
 *                 [--poke FRAME:ADDR:BYTE ...]       set a byte of work RAM (hex) at that frame
 *                 [--call FRAME:ADDR:D0 ...]         run the ROM routine at ADDR (hex) with d0 = d5 = D0
 *                 [--press BTN@FRAME+LEN ...]      BTN: up down left right a b c start
 *                 [--map KEY@FRAME ...]            the dungeon map's buttons; KEY: map next prev
 */
#include "bus.h"
#include "diag.h"
#include "frame.h"
#include "map.h"
#include "music.h"
#include "run.h"
#include "sound.h"
#include "wide.h"
#include "battler.h"
#include "speed.h"
#include "m68k.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct { long at; int what; } mapkeys[32];
static int nmapkey;

static long max_frames = 600, every = 0;
static const char *shot_dir;
static const char *sram_file;
static const char *music_dir;
static struct { int bit; long at, len; } presses[64];
static int npress;
static long fuzz_seed, fuzz_from;
static struct { long at; const char *file; } dumps[512];
static int ndump;
static struct { long at; unsigned addr, d0; } calls[8];
static int ncall;
static struct { long at; unsigned addr, byte; } pokes[64];
static int npoke;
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
        fprintf(stderr, "game frames %llu, sound driver ticks %llu\n", clim_speed_game_frames(), (unsigned long long)sound_ticks);
        clim_save_sram(sram_file);
        finish_wav();
        exit(0);
    }
    for (int i = 0; i < ndump; i++)
        if (n == dumps[i].at) {
            FILE *f = fopen(dumps[i].file, "wb");
            if (f) { fwrite(m68k_ram, 1, 0x10000, f); fclose(f); }
        }
    for (int i = 0; i < npoke; i++)
        if (n == pokes[i].at) m68k_ram[pokes[i].addr & 0xFFFF] = (uint8_t)pokes[i].byte;
    for (int i = 0; i < ncall; i++)
        if (n == calls[i].at) { D(0) = calls[i].d0; D(5) = calls[i].d0; m68k_call(calls[i].addr); }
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
    for (int i = 0; i < nmapkey; i++)
        if (n + 1 == mapkeys[i].at) {
            if (mapkeys[i].what) clim_map_floor_step(mapkeys[i].what);
            else clim_map_toggle();
        }
}

int main(int argc, char **argv) {
    const char *rom = NULL;
    static const char *names[] = {"up", "down", "left", "right", "a", "b", "c", "start"};
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) max_frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot_dir = argv[++i];
        else if (!strcmp(argv[i], "--every") && i + 1 < argc) every = atol(argv[++i]);
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) { wav = fopen(argv[++i], "wb"); if (wav) { char z[44] = {0}; fwrite(z, 1, 44, wav); } }
        else if (!strcmp(argv[i], "--ram") && i + 1 < argc && ndump < 512) {
            char *colon = strchr(argv[++i], ':');
            if (colon) { dumps[ndump].at = atol(argv[i]); dumps[ndump++].file = colon + 1; }
        }
        else if (!strcmp(argv[i], "--poke") && i + 1 < argc && npoke < 64) {
            if (sscanf(argv[++i], "%ld:%x:%x", &pokes[npoke].at, &pokes[npoke].addr, &pokes[npoke].byte) == 3) npoke++;
        }
        else if (!strcmp(argv[i], "--call") && i + 1 < argc && ncall < 8) {
            if (sscanf(argv[++i], "%ld:%x:%u", &calls[ncall].at, &calls[ncall].addr, &calls[ncall].d0) == 3) ncall++;
        }
        else if (!strcmp(argv[i], "--battle") && i + 1 < argc) {
            char *end = NULL;
            battle_at = strtol(argv[++i], &end, 10);
            if (end && *end == ':') battle_formation = strtol(end + 1, NULL, 10);
        }
        else if (!strcmp(argv[i], "--fuzz") && i + 2 < argc) { fuzz_seed = atol(argv[++i]); fuzz_from = atol(argv[++i]); }
        else if (!strcmp(argv[i], "--sram") && i + 1 < argc) sram_file = argv[++i];
        else if (!strcmp(argv[i], "--music") && i + 1 < argc) music_dir = argv[++i];
        else if (!strcmp(argv[i], "--speed") && i + 1 < argc) {
            int v = atoi(argv[++i]);
            if (v != 1 && v != 2 && v != 4) {
                fprintf(stderr, "speed is 1, 2, or 4\n");
                return 2;
            }
            clim_speed_set(v);
        }
        else if (!strcmp(argv[i], "--wide") && i + 1 < argc) {
            const char *s = argv[++i];
            int m = CLIM_WIDE_OFF;
            if (!strcmp(s, "16:9")) m = CLIM_WIDE_16_9;
            else if (!strcmp(s, "21:9")) m = CLIM_WIDE_21_9;
            else if (strcmp(s, "off")) {
                fprintf(stderr, "wide is off, 16:9, or 21:9\n");
                return 2;
            }
            clim_wide_set(m);
        }
        else if (!strcmp(argv[i], "--battle-detail")) clim_battler_set(1);
        else if (!strcmp(argv[i], "--map") && i + 1 < argc && nmapkey < 32) {
            char b[16]; long at;
            if (sscanf(argv[++i], "%15[a-z]@%ld", b, &at) == 2) {
                mapkeys[nmapkey].at = at;
                mapkeys[nmapkey++].what = !strcmp(b, "next") ? 1 : !strcmp(b, "prev") ? -1 : 0;
            }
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
        fprintf(stderr, "usage: climatrol_headless rom.bin [--wide off|16:9|21:9] [--speed 1|2|4] [--music DIR] [--battle-detail] [options]\n");
        return 2;
    }
    clim_music_set_folder(music_dir);
    if (!clim_load(rom, sram_file)) return 1;
    clim_run();
    return 0;
}
