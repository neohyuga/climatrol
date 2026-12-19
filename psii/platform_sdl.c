/* SDL3 front end: window, keyboard, 60 Hz pacing, battery save. */
#include "bus.h"
#include "diag.h"
#include "frame.h"
#include "padmap.h"
#include "run.h"
#include "sound.h"
#include "userdir.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static char sram_path[4096];
static Uint64 next_tick, freq;
static Uint64 last_save;
static SDL_AudioStream *audio;
static SDL_Gamepad *pad;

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

static void quit(void) {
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
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F11)
            SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
        if (e.type == SDL_EVENT_GAMEPAD_ADDED) open_pad(e.gdevice.which);
        if (e.type == SDL_EVENT_GAMEPAD_REMOVED && pad && SDL_GetGamepadID(pad) == e.gdevice.which) {
            SDL_CloseGamepad(pad);
            pad = NULL;
            scan_pads();
        }
    }
    SDL_UpdateTexture(tex, NULL, px, VDP_MAX_W * 4);
    SDL_FRect src = {0, 0, (float)w, (float)h};
    SDL_SetRenderLogicalPresentation(ren, w, h, SDL_LOGICAL_PRESENTATION_LETTERBOX);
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

static void usage(void) {
    fprintf(stderr, "usage: psii rom.bin [save.sram]\n");
}

int main(int argc, char **argv) {
    const char *rom = NULL;
    const char *save_arg = NULL;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] == '-' && a[1]) {
            fprintf(stderr, "unknown option %s\n", a);
            usage();
            return 2;
        }
        if (!rom) rom = a;
        else if (!save_arg) save_arg = a;
        else { usage(); return 2; }
    }
    if (!rom) { usage(); return 2; }
    if (!psii_resolve_save_path(save_arg, rom, sram_path, sizeof sram_path)) return 1;
    fprintf(stderr, "save: %s\n", sram_path);
    if (!psii_load(rom, sram_path)) return 1;
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    win = SDL_CreateWindow("Phantasy Star II", 960, 672, SDL_WINDOW_RESIZABLE);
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
