/* Nintendo Switch front end (devkitA64, libnx, switch-sdl2). The game only: no launcher.
 *
 *   sdmc:/switch/psii/psii.bin     the Rev A ROM (never bundled)
 *   sdmc:/switch/psii/psii.sram    the battery save
 *
 * Controls: D-pad or left stick; Y/B/A = Genesis A/B/C (west/south/east, the desktop places); + = Start.
 * R cycles fast forward (1x, 2x, 4x); L toggles 16:9 widescreen. Hold + and - together for a second to
 * return to the Homebrew Menu. `nxlink -s` shows stdout and stderr on the PC. */
#include "bus.h"
#include "frame.h"
#include "padmap.h"
#include "run.h"
#include "sound.h"
#include "speed.h"
#include "wide.h"

#include <SDL.h>
#include <switch.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define ROOT "/switch/psii"
#define ROM_PATH ROOT "/psii.bin"
#define SAVE_PATH ROOT "/psii.sram"

static int sockets_open;
static int nxlink_sock = -1;

/* libnx hook. nxlinkStdio copied the socket onto stdout and stderr: close all three before the socket
 * service goes down, or bsdsocket aborts and takes hbmenu with it. */
void userAppExit(void) {
    if (sockets_open) {
        fflush(NULL);
        if (nxlink_sock >= 0) { close(STDOUT_FILENO); close(STDERR_FILENO); close(nxlink_sock); }
        socketExit();
    }
}

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static SDL_AudioDeviceID audio;
static Uint32 frame_bytes;                 /* device bytes in one game frame of sound */
static PadState hid;
static uint64_t freq, next_tick, last_save, quit_held_ms;
static int prev_buttons;

/* Timing log, /switch/psii/perf.log: one line every 2 s (first 150 lines). work = the game's own time between
 * frames; show = drawing, vsync and the pacing wait. pads = silence added for an underrun, drops = audio skipped. */
static FILE *perf;
static int perf_lines;
static uint64_t t_exit, w_sum, w_max, s_max, w_over;
static unsigned w_n, st_pads, st_drops, st_qmin = ~0u;

static void perf_flush(uint32_t ms) {
    static uint32_t last;
    if (!perf) { perf = fopen(ROOT "/perf.log", "w"); last = ms; }
    if (!perf || perf_lines >= 150 || ms - last < 2000) return;
    double us = 1e6 / (double)freq;
    fprintf(perf, "t=%us frames=%u work avg %.1f max %.1f ms, over16.7=%llu, show max %.1f ms, pads=%u drops=%u qmin=%u\n",
            ms / 1000, w_n, w_n ? (double)w_sum * us / w_n / 1000.0 : 0.0, (double)w_max * us / 1000.0,
            (unsigned long long)w_over, (double)s_max * us / 1000.0, st_pads, st_drops, st_qmin == ~0u ? 0 : st_qmin);
    fflush(perf);
    perf_lines++;
    last = ms;
    w_sum = w_max = s_max = w_over = 0;
    w_n = st_pads = st_drops = 0;
    st_qmin = ~0u;
}

void platform_audio(const int16_t *s, int n) {
    if (!audio) return;
    Uint32 q = SDL_GetQueuedAudioSize(audio);
    if (q < st_qmin) st_qmin = q;
    /* Underrun guard: keep about three frames queued. The device drains in big slices and a frame that
     * runs long (title screen, menus) would otherwise leave it empty, which crackles. */
    if (q < frame_bytes) {
        st_pads++;
        Uint32 pad = frame_bytes * 3 - q;
        static char zeros[16384];
        if (pad > sizeof zeros) pad = sizeof zeros;
        SDL_QueueAudio(audio, zeros, pad & ~3u);
    }
    /* The game runs a hair above the card's rate under vsync: drop a frame's audio when too much is queued
     * rather than clearing the queue (a clear is a loud click). */
    if (q > frame_bytes * 8) { st_drops++; return; }
    SDL_QueueAudio(audio, s, (Uint32)n * 4);
}

void platform_fatal(const char *report) {
    fprintf(stderr, "FATAL: %s\n", report);
}

static void leave(int code) {
    psii_save_sram(SAVE_PATH);
    if (audio) SDL_CloseAudioDevice(audio);
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    SDL_Quit();
    exit(code);
}

static uint8_t read_pad(void) {
    padUpdate(&hid);
    uint64_t d = padGetButtons(&hid);
    HidAnalogStickState st = padGetStickPos(&hid, 0);
    PsiiPad in = {0};
    in.west = !!(d & HidNpadButton_Y);
    in.south = !!(d & HidNpadButton_B);
    in.east = !!(d & HidNpadButton_A);
    in.start = !!(d & HidNpadButton_Plus);
    in.up = !!(d & HidNpadButton_Up);
    in.down = !!(d & HidNpadButton_Down);
    in.left = !!(d & HidNpadButton_Left);
    in.right = !!(d & HidNpadButton_Right);
    in.axis_x = st.x;                    /* libnx: +-32767, up is positive */
    in.axis_y = -st.y;                   /* PsiiPad: up is negative */
    return psii_map_pad(&in);
}

void platform_frame(const uint32_t *px, int w, int h) {
    uint64_t t_in = SDL_GetPerformanceCounter();
    if (t_exit) {
        uint64_t w = t_in - t_exit;
        w_sum += w; w_n++;
        if (w > w_max) w_max = w;
        if ((double)w * 1000.0 / (double)freq > 16.7) w_over++;
    }
    if (!appletMainLoop()) leave(0);

    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) leave(0);
    }

    SDL_UpdateTexture(tex, NULL, px, VDP_MAX_W * 4);
    SDL_Rect src = {0, 0, w, h};
    SDL_RenderSetLogicalSize(ren, w, h);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, &src, NULL);
    SDL_RenderPresent(ren);

    bus_pad[0] = read_pad();

    uint64_t d = padGetButtonsDown(&hid);
    uint64_t held = padGetButtons(&hid);
    if (d & HidNpadButton_R) psii_speed_cycle();
    if (d & HidNpadButton_L) {
        static int wide;
        wide = !wide;
        psii_wide_set(wide ? PSII_WIDE_16_9 : PSII_WIDE_OFF);
    }
    (void)prev_buttons;

    /* pace to 59.92 Hz (vsync alone would run 60) */
    uint64_t now = SDL_GetPerformanceCounter();
    if (!next_tick || now > next_tick + freq / 10) next_tick = now;
    next_tick += (uint64_t)((double)freq / 59.92);
    if (next_tick > now) SDL_Delay((Uint32)((double)(next_tick - now) * 1000.0 / (double)freq));

    uint32_t ms = SDL_GetTicks();
    perf_flush(ms);
    if (ms - last_save > 2000) { psii_save_sram(SAVE_PATH); last_save = ms; }

    if ((held & HidNpadButton_Plus) && (held & HidNpadButton_Minus)) {
        if (!quit_held_ms) quit_held_ms = ms ? ms : 1;
        else if (ms - quit_held_ms >= 1000) leave(0);
    } else {
        quit_held_ms = 0;
    }
    t_exit = SDL_GetPerformanceCounter();
    if (t_exit - t_in > s_max) s_max = t_exit - t_in;
}

static void show_error_and_wait(const char *msg) {
    consoleInit(NULL);
    printf("Phantasy Star II\n\n%s\n\nPress + to exit.\n", msg);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState p;
    padInitializeDefault(&p);
    while (appletMainLoop()) {
        padUpdate(&p);
        if (padGetButtonsDown(&p) & HidNpadButton_Plus) break;
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    if (R_SUCCEEDED(socketInitializeDefault())) {
        sockets_open = 1;
        nxlink_sock = nxlinkStdio();
    }
    mkdir("/switch", 0777);
    mkdir(ROOT, 0777);

    char why[192];
    why[0] = 0;
    if (!psii_rom_check(ROM_PATH, why, sizeof why)) {
        char msg[512];
        snprintf(msg, sizeof msg, "Put the Rev A ROM at sdmc:" ROM_PATH "\n\n%s", why);
        show_error_and_wait(msg);
        return 1;
    }
    char save[256];
    char err[192];
    err[0] = 0;
    if (!psii_boot_prepare(ROM_PATH, SAVE_PATH, NULL, 0, NULL, 0, NULL, save, sizeof save, err, sizeof err) ||
        !psii_load(ROM_PATH, save)) {
        const char *why2 = psii_load_error();
        show_error_and_wait(err[0] ? err : (why2 && why2[0] ? why2 : "could not start"));
        return 1;
    }
    fprintf(stderr, "save: %s\n", save);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&hid);

    /* homebrew starts at the 1020 MHz CPU clock; ask for the 1785 MHz stock maximum */
    /* an empty file named noboost in ROOT keeps the default clock (to compare timing logs) */
    if (access(ROOT "/noboost", F_OK) != 0 && R_SUCCEEDED(clkrstInitialize())) {
        ClkrstSession cpu;
        if (R_SUCCEEDED(clkrstOpenSession(&cpu, PcvModuleId_CpuBus, 3))) clkrstSetClockRate(&cpu, 1785000000);
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    win = SDL_CreateWindow("Phantasy Star II", 0, 0, 1280, 720, SDL_WINDOW_FULLSCREEN);
    ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
    if (!ren) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, VDP_MAX_W, VDP_MAX_H);
    if (!tex) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }

    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = SOUND_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 2048;
    audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);   /* 0: SDL converts to what the device takes */
    if (audio) {
        frame_bytes = (Uint32)((double)have.freq * have.channels * 2 / 59.92) & ~3u;
        SDL_PauseAudioDevice(audio, 0);
    } else {
        fprintf(stderr, "no audio: %s\n", SDL_GetError());
    }
    freq = SDL_GetPerformanceFrequency();

    psii_run();
    leave(0);
    return 0;
}
