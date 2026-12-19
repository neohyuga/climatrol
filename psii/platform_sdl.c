/* SDL3 front end: window, keyboard, 60 Hz pacing, battery save. */
#include "bus.h"
#include "diag.h"
#include "frame.h"
#include "padmap.h"
#include "run.h"
#include "sound.h"
#include "userdir.h"
#include "wincfg.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static char sram_path[4096];
static Uint64 next_tick, freq;
static Uint64 last_save;
static SDL_AudioStream *audio;
static SDL_Gamepad *pad;
static PsiiWindow wcfg;

void platform_audio(const int16_t *s, int n) {
    if (!audio) return;
    /* keep about 4 frames queued: drop what piles up if the window was stalled */
    if (SDL_GetAudioStreamQueued(audio) > SOUND_RATE * 4 * 6 / 60) SDL_ClearAudioStream(audio);
    SDL_PutAudioStreamData(audio, s, n * 4);
}

void platform_fatal(const char *report) {
    fprintf(stderr, "FATAL: %s\n", report);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Phantasy Star II", report, win);
}

static void open_pad(SDL_JoystickID id) {
    if (!pad) pad = SDL_OpenGamepad(id);
}

static void scan_pads(void) {
    int n = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&n);
    if (!ids) return;
    for (int i = 0; i < n && !pad; i++) open_pad(ids[i]);
    SDL_free(ids);
}

static void remember_size(void) {
    if (!win || (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN)) return;
    int w = 0, h = 0;
    SDL_GetWindowSize(win, &w, &h);
    if (w >= 320 && w <= 7680 && h >= 224 && h <= 4320) {
        wcfg.width = w;
        wcfg.height = h;
    }
}

static void quit(void) {
    remember_size();
    psii_window_save(&wcfg);
    psii_save_sram(sram_path);
    if (pad) SDL_CloseGamepad(pad);
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    SDL_Quit();
    exit(0);
}

static uint8_t read_keyboard(void) {
    const bool *k = SDL_GetKeyboardState(NULL);
    uint8_t p = 0;
    if (k[SDL_SCANCODE_UP]) p |= PAD_UP;
    if (k[SDL_SCANCODE_DOWN]) p |= PAD_DOWN;
    if (k[SDL_SCANCODE_LEFT]) p |= PAD_LEFT;
    if (k[SDL_SCANCODE_RIGHT]) p |= PAD_RIGHT;
    if (k[SDL_SCANCODE_Z]) p |= PAD_A;
    if (k[SDL_SCANCODE_X]) p |= PAD_B;
    if (k[SDL_SCANCODE_C]) p |= PAD_C;
    if (k[SDL_SCANCODE_RETURN]) p |= PAD_START;
    return p;
}

static uint8_t read_gamepad(void) {
    if (!pad) return 0;
    PsiiPad in = {0};
    in.west = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_WEST);
    in.south = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH);
    in.east = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_EAST);
    in.start = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START);
    in.up = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP);
    in.down = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    in.left = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    in.right = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    in.axis_x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
    in.axis_y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
    return psii_map_pad(&in);
}

static uint8_t read_pad(void) {
    return (uint8_t)(read_keyboard() | read_gamepad());
}

void platform_frame(const uint32_t *px, int w, int h) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) quit();
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) quit();
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F11) {
            int fs = !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN);
            SDL_SetWindowFullscreen(win, fs);
            wcfg.fullscreen = fs;
        }
        if (e.type == SDL_EVENT_WINDOW_RESIZED) remember_size();
        if (e.type == SDL_EVENT_GAMEPAD_ADDED) open_pad(e.gdevice.which);
        if (e.type == SDL_EVENT_GAMEPAD_REMOVED && pad && SDL_GetGamepadID(pad) == e.gdevice.which) {
            SDL_CloseGamepad(pad);
            pad = NULL;
            scan_pads();
        }
    }
    SDL_UpdateTexture(tex, NULL, px, VDP_MAX_W * 4);
    SDL_FRect src = {0, 0, (float)w, (float)h};
    SDL_RendererLogicalPresentation mode = wcfg.integer_scale
        ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE : SDL_LOGICAL_PRESENTATION_LETTERBOX;
    SDL_SetRenderLogicalPresentation(ren, w, h, mode);
    SDL_RenderClear(ren);
    SDL_RenderTexture(ren, tex, &src, NULL);
    SDL_RenderPresent(ren);
    bus_pad[0] = read_pad();

    /* 59.92 frames a second */
    Uint64 now = SDL_GetPerformanceCounter();
    if (!next_tick || now > next_tick + freq / 10) next_tick = now;
    next_tick += (Uint64)((double)freq / 59.92);
    if (next_tick > now) SDL_DelayPrecise((Uint64)((double)(next_tick - now) * 1e9 / (double)freq));

    if (SDL_GetTicks() - last_save > 2000) { psii_save_sram(sram_path); last_save = SDL_GetTicks(); }
}

static int opt_fullscreen = -1;
static int opt_scale;

static void usage(FILE *out) {
    fprintf(out,
        "usage: psii [options] rom.bin [save.sram]\n"
        "  --fullscreen     start fullscreen\n"
        "  --windowed       start in a window\n"
        "  --scale N        window is N times 320x224 (N is 1 to 8)\n"
        "  --help           show this text\n"
        "\n"
        "The save file defaults to $XDG_DATA_HOME/psii-recomp/psii.sram\n"
        "(or ~/.local/share/psii-recomp/psii.sram). A save path overrides it.\n"
        "Window size and fullscreen are kept in\n"
        "$XDG_CONFIG_HOME/psii-recomp/config.ini (or ~/.config/psii-recomp/).\n"
        "\n"
        "With no ROM path, psii looks for psii.bin in that data directory,\n"
        "then waits for one to be dropped on the window.\n"
        "\n"
        "Keys: arrows, Z/X/C = A/B/C, Enter = Start, Esc quits, F11 fullscreen.\n"
        "Pad: D-pad and left stick, west = A, south = B, east = C, Start = Start.\n");
}

static int ensure_sdl(void) {
    if (SDL_WasInit(SDL_INIT_VIDEO)) return 1;
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 0;
    }
    return 1;
}

static void rom_location(char *out, size_t n) {
    char dir[4096];
    if (!psii_data_dir(dir, sizeof dir) || snprintf(out, n, "%s/psii.bin", dir) >= (int)n)
        snprintf(out, n, "%s", "~/.local/share/psii-recomp/psii.bin");
}

static void rom_message(char *out, size_t n, const char *where) {
    snprintf(out, n,
        "No ROM found.\n"
        "\n"
        "Put the cartridge image at:\n"
        "  %s\n"
        "or pass a path:  psii /path/to/psii.bin\n"
        "or drag a file onto this window.\n"
        "\n"
        "This port expects the byte-identical rebuild of the disassembly\n"
        "(SHA-1 0711080e968490a6b8c5fafbb9db3e62ba597231, 786432 bytes),\n"
        "not a raw dump. tools/prepare_rom.py checks a dump and writes\n"
        "rom/psii.bin. tools/build_disasm.py rebuilds that image and\n"
        "checks it is byte-identical.\n",
        where);
}

static void draw_lines(SDL_Renderer *r, const char *text) {
    SDL_SetRenderDrawColor(r, 16, 24, 48, 255);
    SDL_RenderClear(r);
    SDL_SetRenderDrawColor(r, 232, 226, 208, 255);
    float y = 16;
    const char *p = text;
    char line[96];
    while (*p && y < 400) {
        int i = 0;
        while (*p && *p != '\n' && i < (int)sizeof line - 1) line[i++] = *p++;
        line[i] = 0;
        if (*p == '\n') p++;
        SDL_RenderDebugText(r, 16, y, line[0] ? line : " ");
        y += 10;
    }
    SDL_RenderPresent(r);
}

/* Small window until a ROM is dropped. 1 if out holds a path, 0 if the user quit. */
static int wait_for_rom(char *out, size_t n, const char *message) {
    if (!ensure_sdl()) return 0;
    SDL_Window *picker = SDL_CreateWindow("psii-recomp", 760, 340, 0);
    SDL_Renderer *pr = picker ? SDL_CreateRenderer(picker, NULL) : NULL;
    if (!pr) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        if (picker) SDL_DestroyWindow(picker);
        return 0;
    }
    int got = 0;
    while (!got) {
        draw_lines(pr, message);
        SDL_Event e;
        if (!SDL_WaitEventTimeout(&e, 200)) continue;
        do {
            if (e.type == SDL_EVENT_QUIT) goto done;
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) goto done;
            if (e.type == SDL_EVENT_DROP_FILE && e.drop.data && e.drop.data[0]) {
                int wrote = snprintf(out, n, "%s", e.drop.data);
                got = wrote > 0 && (size_t)wrote < n;
            }
        } while (!got && SDL_PollEvent(&e));
    }
done:
    SDL_DestroyRenderer(pr);
    SDL_DestroyWindow(picker);
    return got;
}

#ifdef __ANDROID__
__attribute__((visibility("default")))
#endif
int main(int argc, char **argv) {
    const char *rom = NULL;
    const char *save_arg = NULL;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--help")) { usage(stdout); return 0; }
        if (!strcmp(a, "--fullscreen")) { opt_fullscreen = 1; continue; }
        if (!strcmp(a, "--windowed")) { opt_fullscreen = 0; continue; }
        if (!strcmp(a, "--scale")) {
            if (i + 1 >= argc) { fprintf(stderr, "scale needs a number\n"); usage(stderr); return 2; }
            char *end = NULL;
            long n = strtol(argv[++i], &end, 10);
            if (!end || *end || n < 1 || n > 8) {
                fprintf(stderr, "scale must be 1 to 8\n");
                usage(stderr);
                return 2;
            }
            opt_scale = (int)n;
            continue;
        }
        if (a[0] == '-' && a[1]) {
            fprintf(stderr, "unknown option %s\n", a);
            usage(stderr);
            return 2;
        }
        if (!rom) rom = a;
        else if (!save_arg) save_arg = a;
        else { usage(stderr); return 2; }
    }
    char rom_buf[4096];
    char where[4096];
    char message[4600];
    int supplied = rom != NULL;
    rom_location(where, sizeof where);
    rom_message(message, sizeof message, where);
    if (!rom && snprintf(rom_buf, sizeof rom_buf, "%s", where) < (int)sizeof rom_buf && access(rom_buf, F_OK) == 0)
        rom = rom_buf;
    psii_window_load(&wcfg);
    psii_window_apply(&wcfg, opt_fullscreen, opt_scale);
    fprintf(stderr, "window: %dx%d%s\n", wcfg.width, wcfg.height, wcfg.fullscreen ? " fullscreen" : "");
    for (;;) {
        if (!rom) {
            fprintf(stderr, "%s", message);
            if (!wait_for_rom(rom_buf, sizeof rom_buf, message)) return 2;
            rom = rom_buf;
            supplied = 0;
        }
        if (!psii_resolve_save_path(save_arg, rom, sram_path, sizeof sram_path)) return 1;
        fprintf(stderr, "save: %s\n", sram_path);
        if (psii_load(rom, sram_path)) break;
        if (supplied) return 1;
        fprintf(stderr, "\n%s", message);
        rom = NULL;
    }
    if (!ensure_sdl()) return 1;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
    if (wcfg.fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
    win = SDL_CreateWindow("Phantasy Star II", wcfg.width, wcfg.height, flags);
    ren = win ? SDL_CreateRenderer(win, NULL) : NULL;
    if (!ren) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_SetRenderVSync(ren, 0);
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, VDP_MAX_W, VDP_MAX_H);
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, SOUND_RATE};
    audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (audio) SDL_ResumeAudioStreamDevice(audio);
    else fprintf(stderr, "no audio: %s\n", SDL_GetError());
    freq = SDL_GetPerformanceFrequency();
    scan_pads();
    psii_run();
    return 0;
}
