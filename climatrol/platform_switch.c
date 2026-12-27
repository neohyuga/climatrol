/* Nintendo Switch front end (devkitA64, libnx, switch-sdl2). The same launcher as the desktop, then the game.
 *
 *   sdmc:/switch/climatrol/climatrol.bin     the Rev A ROM (never bundled); more images can sit in climatrol/roms/
 *   sdmc:/switch/climatrol/climatrol.sram  the battery save
 *   sdmc:/switch/climatrol/config.ini   the launcher's settings
 *
 * Launcher: D-pad or left stick moves, A confirms, B goes back; the touch screen taps rows. Hold + and - together
 * for a second to return to the Homebrew Menu.
 * Game: D-pad or left stick; Y/B/A = Genesis A/B/C (west/south/east, the desktop places); + = Start.
 * R cycles fast forward (1x, 2x, 4x); L toggles 16:9 widescreen. Hold + and - for a second to return to the
 * launcher. `nxlink -s` shows stdout and stderr on the PC. */
#include "bus.h"
#include "frame.h"
#include "launcher.h"
#include "padmap.h"
#include "run.h"
#include "settings.h"
#include "sound.h"
#include "speed.h"
#include "map.h"
#include "musicscreen.h"
#include "stats.h"
#include "touch.h"
#include "userdir.h"
#include "wide.h"
#include "battler.h"

#include <SDL.h>
#include <switch.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define ROOT "/switch/climatrol"

static int sockets_open;
static int nxlink_sock = -1;

static ClkrstSession cpu;
static int cpu_service, cpu_open;
static u32 cpu_hz_before;                  /* what to put back; 0: nothing was changed */

/* libnx hook. nxlinkStdio copied the socket onto stdout and stderr: close all three before the socket
 * service goes down, or bsdsocket aborts and takes hbmenu with it. */
void userAppExit(void) {
    if (cpu_hz_before) clkrstSetClockRate(&cpu, cpu_hz_before);
    if (cpu_open) clkrstCloseSession(&cpu);
    if (cpu_service) clkrstExit();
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
static ClimLauncherCfg cfg;
static char sram_path[512];
static jmp_buf game_jmp;
static int in_game, wide_on, pad_armed;
static int asking;                         /* the quit question is up: + and - do not count */

/* Timing log, /switch/climatrol/perf.log: one line every 2 s (first 900 lines, half an hour). work = the game's own time between
 * frames; show = drawing, vsync and the pacing wait. pads = silence added for an underrun, drops = audio skipped. */
static FILE *perf;
static int perf_lines;
static uint64_t t_exit, w_sum, w_max, s_max, w_over;
static unsigned w_n, st_pads, st_drops, st_qmin = ~0u;

/* Sleep leaves the CPU back at its default clock, so look once a second and ask again. */
static void keep_boost(uint32_t ms) {
    static uint32_t last;
    if (!cpu_hz_before || ms - last < 1000) return;
    last = ms;
    u32 hz = 0;
    if (R_FAILED(clkrstGetClockRate(&cpu, &hz)) || hz >= 1785000000) return;
    Result rc = clkrstSetClockRate(&cpu, 1785000000);
    if (perf) {
        fprintf(perf, "t=%us cpu was %uMHz, asked for 1785 again (result 0x%x)\n", ms / 1000,
                (unsigned)(hz / 1000000), (unsigned)rc);
        fflush(perf);
    }
}

static void perf_flush(uint32_t ms) {
    static uint32_t last;
    if (!perf) { perf = fopen(ROOT "/perf.log", "w"); last = ms; }
    if (!perf || perf_lines >= 900 || ms - last < 2000) return;
    double us = 1e6 / (double)freq;
    u32 hz = 0;
    if (cpu_open) clkrstGetClockRate(&cpu, &hz);
    fprintf(perf, "t=%us cpu=%uMHz frames=%u work avg %.1f max %.1f ms, over16.7=%llu, show max %.1f ms, pads=%u drops=%u qmin=%u\n",
            ms / 1000, (unsigned)(hz / 1000000), w_n, w_n ? (double)w_sum * us / w_n / 1000.0 : 0.0, (double)w_max * us / 1000.0,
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
    if (in_game) clim_save_sram(sram_path);
    if (audio) SDL_CloseAudioDevice(audio);
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    SDL_Quit();
    if (perf) fclose(perf);
    exit(code);
}

static void read_pad_struct(ClimPad *p) {
    padUpdate(&hid);
    uint64_t d = padGetButtons(&hid);
    HidAnalogStickState st = padGetStickPos(&hid, 0);
    ClimPad in = {0};
    in.west = !!(d & HidNpadButton_Y);
    in.south = !!(d & HidNpadButton_B);
    in.east = !!(d & HidNpadButton_A);
    in.start = !!(d & HidNpadButton_Plus);
    in.up = !!(d & HidNpadButton_Up);
    in.down = !!(d & HidNpadButton_Down);
    in.left = !!(d & HidNpadButton_Left);
    in.right = !!(d & HidNpadButton_Right);
    in.axis_x = st.x;                    /* libnx: +-32767, up is positive */
    in.axis_y = -st.y;                   /* ClimPad: up is negative */
    *p = in;
}

/* A music pack chosen in the game is the launcher's setting too. */
static void keep_music_choice(void) {
    char name[sizeof cfg.music_pack];
    if (!clim_musicscreen_take(name, sizeof name)) return;
    cfg.music_on = name[0] != 0;
    if (cfg.music_on) snprintf(cfg.music_pack, sizeof cfg.music_pack, "%s", name);
    clim_launcher_cfg_save(&cfg);
}

static uint8_t read_pad(void) {
    ClimPad in;
    read_pad_struct(&in);
    return clim_map_pad(&in);
}

/* + and - held together for a second */
static int ask(const char *question, const char *line1, const char *line2, const char *stay, const char *go);

static int quit_combo(uint64_t held, uint32_t ms) {
    if ((held & HidNpadButton_Plus) && (held & HidNpadButton_Minus)) {
        if (!quit_held_ms) quit_held_ms = ms ? ms : 1;
        else if (ms - quit_held_ms >= 1000) return 1;
    } else {
        quit_held_ms = 0;
    }
    return 0;
}

static SDL_Rect shown_src;   /* the last frame, to draw again behind the question */
static SDL_FRect shown_game;

static void behind_question(void *ud) {
    (void)ud;
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    if (in_game) SDL_RenderCopyF(ren, tex, &shown_src, &shown_game);
}

static int ask(const char *question, const char *line1, const char *line2, const char *stay, const char *go) {
    asking = 1;
    pad_armed = 0;
    quit_held_ms = 0;
    int yes = clim_confirm(ren, NULL, 0, behind_question, NULL, question, line1, line2, stay, go);
    asking = 0;
    clim_stats_break();                  /* the time it was up was not played */
    pad_armed = 0;
    quit_held_ms = 0;
    next_tick = 0;
    t_exit = 0;
    return yes;
}

/* The launcher's pad: the same buttons, read with libnx so that Nintendo's A confirms and B goes back (SDL's
 * labels are positional). Nothing counts until every button has been let go once after the launcher opens: the
 * A that started the app, or the + and - that left the game, would otherwise act at once. */
int clim_switch_pad(ClimPad *out) {
    if (!appletMainLoop()) leave(0);
    read_pad_struct(out);
    uint64_t held = padGetButtons(&hid);
    const uint64_t any = HidNpadButton_A | HidNpadButton_B | HidNpadButton_X | HidNpadButton_Y |
                         HidNpadButton_Plus | HidNpadButton_Minus;
    if (!pad_armed) {
        if (!(held & any)) pad_armed = 1;
        memset(out, 0, sizeof *out);
        quit_held_ms = 0;
        return 1;
    }
    if (!asking && quit_combo(held, SDL_GetTicks())) {
        if (ask("Quit Climatrol?", NULL, NULL, "Stay", "Quit")) leave(0);
        memset(out, 0, sizeof *out);
    }
    return 1;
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
        if (e.type == SDL_QUIT) leave(0);      /* the system is closing the app */
    }

    SDL_UpdateTexture(tex, NULL, px, VDP_MAX_W * 4);
    SDL_Rect src = {0, 0, w, h};
    /* letterbox by hand: the picture is placed in output pixels (integer scale) */
    int ow = 1280, oh = 720;
    SDL_GetRendererOutputSize(ren, &ow, &oh);
    float k = (float)ow / (float)w;
    if ((float)oh / (float)h < k) k = (float)oh / (float)h;
    if (cfg.win.integer_scale && k >= 1.f) k = (float)(int)k;
    SDL_FRect game = {0, 0, (float)(int)((float)w * k), (float)(int)((float)h * k)};
    game.x = (float)(int)(((float)ow - game.w) / 2.f);
    game.y = (float)(int)(((float)oh - game.h) / 2.f);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    SDL_RenderCopyF(ren, tex, &src, &game);
    SDL_RenderPresent(ren);
    shown_src = src;
    shown_game = game;

    bus_pad[0] = read_pad();
    keep_music_choice();

    uint64_t d = padGetButtonsDown(&hid);
    uint64_t held = padGetButtons(&hid);
    clim_map_hints(CLIM_MAP_SWITCH);
    if (d & HidNpadButton_X) clim_map_toggle();
    if (clim_map_shown()) {
        if (d & HidNpadButton_R) clim_map_floor_step(1);
        if (d & HidNpadButton_L) clim_map_floor_step(-1);
    } else if (d & HidNpadButton_R) clim_speed_cycle();
    if (!clim_map_shown() && (d & HidNpadButton_L)) {
        wide_on = !wide_on;
        clim_wide_set(wide_on ? CLIM_WIDE_16_9 : CLIM_WIDE_OFF);
    }

    /* pace to 59.92 Hz (vsync alone would run 60) */
    uint64_t now = SDL_GetPerformanceCounter();
    if (!next_tick || now > next_tick + freq / 10) next_tick = now;
    next_tick += (uint64_t)((double)freq / 59.92);
    if (next_tick > now) SDL_Delay((Uint32)((double)(next_tick - now) * 1000.0 / (double)freq));

    uint32_t ms = SDL_GetTicks();
    perf_flush(ms);
    keep_boost(ms);
    if (ms - last_save > 2000) { clim_save_sram(sram_path); last_save = ms; }

    if (quit_combo(held, ms) && ask("Return to the launcher?", "Anything since your last save", "will be lost.",
                                    "Keep playing", "Leave the game")) {
        /* back to the launcher, as the desktop does */
        clim_save_sram(sram_path);
        if (audio) SDL_ClearQueuedAudio(audio);
        longjmp(game_jmp, 1);
    }
    t_exit = SDL_GetPerformanceCounter();
    if (t_exit - t_in > s_max) s_max = t_exit - t_in;
}

static void play_game(void) {
    in_game = 1;
    t_exit = next_tick = 0;
    quit_held_ms = 0;
    if (setjmp(game_jmp) == 0) clim_run();
    in_game = 0;
    clim_unload();
    if (audio) SDL_ClearQueuedAudio(audio);
    bus_pad[0] = bus_pad[1] = 0;
    quit_held_ms = 0;
    pad_armed = 0;
}

static char boot_note[192];

static int boot_game(const char *rom) {
    char err[192];
    err[0] = 0;
    if (!clim_boot_prepare(rom, NULL, cfg.save_dir, cfg.music_on, cfg.music_pack,
                           sram_path, sizeof sram_path, err, sizeof err)) {
        snprintf(boot_note, sizeof boot_note, "%s", err[0] ? err : "could not start");
        return 0;
    }
    fprintf(stderr, "save: %s\n", sram_path);
    wide_on = cfg.widescreen != CLIM_WIDE_OFF;
    clim_wide_set(cfg.widescreen);
    clim_battler_set(cfg.battle_detail);
    clim_speed_set(1);
    if (!clim_load(rom, sram_path)) {
        const char *why = clim_load_error();
        snprintf(boot_note, sizeof boot_note, "%s", why && why[0] ? why : "could not start");
        return 0;
    }
    boot_note[0] = 0;
    return 1;
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    if (R_SUCCEEDED(socketInitializeDefault())) {
        sockets_open = 1;
        nxlink_sock = nxlinkStdio();
    }
    mkdir("/switch", 0777);
    mkdir(ROOT, 0777);

    clim_launcher_cfg_load(&cfg);
    clim_wide_set(cfg.widescreen);
    clim_battler_set(cfg.battle_detail);
    clim_touch_set_opacity(cfg.win.touch_opacity / 100.f);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&hid);

    /* homebrew starts at the 1020 MHz CPU clock; ask for the 1785 MHz stock maximum */
    /* an empty file named noboost in ROOT keeps the default clock (to compare timing logs) */
    /* userAppExit puts the clock back and closes the service */
    cpu_service = R_SUCCEEDED(clkrstInitialize());
    if (cpu_service && R_SUCCEEDED(clkrstOpenSession(&cpu, PcvModuleId_CpuBus, 3))) {
        cpu_open = 1;                                  /* (also read by the timing log) */
        if (access(ROOT "/noboost", F_OK) != 0 && R_SUCCEEDED(clkrstGetClockRate(&cpu, &cpu_hz_before))) {
            clkrstSetClockRate(&cpu, 1785000000);
        }
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    win = SDL_CreateWindow("Climatrol", 0, 0, 1280, 720, SDL_WINDOW_FULLSCREEN);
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

    char session[CLIM_CFG_PATH];
    session[0] = 0;
    char save_buf[512];
    save_buf[0] = 0;
    int open_page = CLIM_PAGE_MAIN;
    {
        char path[512];
        if (!(clim_resolve_rom_path(NULL, cfg.rom_path, path, sizeof path) && clim_rom_check(path, NULL, 0)))
            open_page = CLIM_PAGE_SETTINGS;
    }
    for (;;) {
        ClimLauncherHost host;
        memset(&host, 0, sizeof host);
        host.win = win;
        host.ren = ren;
        host.session_rom = session;
        host.session_rom_n = sizeof session;
        host.open_page = open_page;
        if (boot_note[0]) {
            snprintf(host.status, sizeof host.status, "%s", boot_note);
            boot_note[0] = 0;
        }
        pad_armed = 0;
        int rc = clim_launcher_run(&cfg, &host, save_buf, sizeof save_buf);
        open_page = CLIM_PAGE_MAIN;
        if (!rc) leave(0);
        if (!boot_game(session)) { open_page = CLIM_PAGE_SETTINGS; continue; }
        play_game();
    }
}
