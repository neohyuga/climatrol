/* SDL3 front end: window, keyboard, 60 Hz pacing, battery save. */
#include "bus.h"
#include "diag.h"
#include "frame.h"
#include "padmap.h"
#include "run.h"
#include "sound.h"
#include "settings.h"
#include "touch.h"
#include "userdir.h"
#include "wincfg.h"
#include "wide.h"
#ifdef __ANDROID__
#include "platform_android.h"
#endif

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

#define PSII_TOUCH_SLOTS 8
static struct {
    SDL_FingerID id;
    float x, y;
    int down;
} touch_slots[PSII_TOUCH_SLOTS];
static PsiiTouchPoint touch_pts[PSII_TOUCH_SLOTS];
static int touch_n;
static int touch_is_active;
static int pad_used;
static int had_physical_key;
static Uint64 last_key_ms;
static SDL_FRect game_out;
static int out_w, out_h;

void platform_audio(const int16_t *s, int n) {
    if (!audio) return;
    /* keep about 4 frames queued: drop what piles up if the window was stalled */
    if (SDL_GetAudioStreamQueued(audio) > SOUND_RATE * 4 * 6 / 60) {
#ifdef __ANDROID__
        /* A bursty callback can step over the cap. Keep the newest two frames. */
        int keep = SOUND_RATE * 4 * 2 / 60;
        int drop = (SDL_GetAudioStreamQueued(audio) - keep) & ~3;
        uint8_t junk[2048];
        while (drop > 0) {
            int chunk = drop > (int)sizeof junk ? (int)sizeof junk : drop;
            int got = SDL_GetAudioStreamData(audio, junk, chunk);
            if (got <= 0) break;
            drop -= got;
        }
#else
        SDL_ClearAudioStream(audio);
#endif
    }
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

static void touch_slot(SDL_FingerID id, float x, float y, int down) {
    int free_i = -1;
    for (int i = 0; i < PSII_TOUCH_SLOTS; i++) {
        if (touch_slots[i].down && touch_slots[i].id == id) {
            if (down) {
                touch_slots[i].x = x;
                touch_slots[i].y = y;
            } else {
                touch_slots[i].down = 0;
            }
            return;
        }
        if (!touch_slots[i].down && free_i < 0) free_i = i;
    }
    if (down && free_i >= 0) {
        touch_slots[free_i].id = id;
        touch_slots[free_i].x = x;
        touch_slots[free_i].y = y;
        touch_slots[free_i].down = 1;
    }
}

static int touchscreen_present(void) {
    int n = 0;
    SDL_TouchID *ids = SDL_GetTouchDevices(&n);
    if (ids) SDL_free(ids);
    return n > 0;
}

/* A phone with only a touchscreen shows the pad at once. A connected gamepad
 * or a physical key hides it until the next finger. */
static int touch_controls_visible(void) {
    if (pad_used) return 0;
    if (had_physical_key && SDL_GetTicks() - last_key_ms < 4000) return 0;
    if (!touchscreen_present()) return 0;
    if (pad && !touch_is_active) return 0;
    return 1;
}

/* Normalized finger positions become output pixels. Logical presentation maps
 * a letterbox touch outside the picture; convert, then undo that map. */
static int finger_to_output(float nx, float ny, float *ox, float *oy) {
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_EVENT_FINGER_MOTION;
    ev.tfinger.x = nx;
    ev.tfinger.y = ny;
    if (!SDL_ConvertEventToRenderCoordinates(ren, &ev)) return 0;
    int lw = 0, lh = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    SDL_GetRenderLogicalPresentation(ren, &lw, &lh, &mode);
    if (mode != SDL_LOGICAL_PRESENTATION_DISABLED && lw > 0 && lh > 0) {
        SDL_FRect pres;
        if (!SDL_GetRenderLogicalPresentationRect(ren, &pres)) return 0;
        *ox = pres.x + ev.tfinger.x * pres.w / (float)lw;
        *oy = pres.y + ev.tfinger.y * pres.h / (float)lh;
        return 1;
    }
    *ox = ev.tfinger.x;
    *oy = ev.tfinger.y;
    return 1;
}

static void touch_points_from_fingers(void) {
    touch_n = 0;
    for (int i = 0; i < PSII_TOUCH_SLOTS; i++) {
        if (!touch_slots[i].down) continue;
        float ox, oy;
        if (!finger_to_output(touch_slots[i].x, touch_slots[i].y, &ox, &oy)) continue;
        touch_pts[touch_n].x = ox;
        touch_pts[touch_n].y = oy;
        touch_n++;
    }
}

static void touch_label(const PsiiTouchRect *r, const char *text, int alpha) {
    int len = (int)strlen(text);
    if (len < 1 || r->w < 8.f || r->h < 8.f) return;
    float scale = r->h / (SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * 2.2f);
    float fit = r->w / ((float)len * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
    if (scale > fit) scale = fit;
    if (scale < 1.f) scale = 1.f;
    if (scale > 6.f) scale = 6.f;
    float tw = (float)len * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * scale;
    float th = (float)SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * scale;
    if (tw > r->w) {
        scale *= r->w / tw;
        tw = (float)len * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * scale;
        th = (float)SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * scale;
    }
    SDL_SetRenderScale(ren, scale, scale);
    SDL_SetRenderDrawColor(ren, 240, 236, 220, (Uint8)alpha);
    SDL_RenderDebugText(ren,
                        (r->x + (r->w - tw) * 0.5f) / scale,
                        (r->y + (r->h - th) * 0.5f) / scale,
                        text);
    SDL_SetRenderScale(ren, 1.f, 1.f);
}

static void touch_button(const PsiiTouchRect *r, const char *label, int alpha) {
    SDL_FRect fr = {r->x, r->y, r->w, r->h};
    SDL_SetRenderDrawColor(ren, 16, 20, 28, (Uint8)alpha);
    SDL_RenderFillRect(ren, &fr);
    SDL_SetRenderDrawColor(ren, 212, 175, 55, (Uint8)alpha);
    SDL_RenderRect(ren, &fr);
    touch_label(r, label, alpha);
}

static void draw_touch_controls(void) {
    if (!touch_controls_visible() || out_w < 1 || out_h < 1) return;
    int lw = 0, lh = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    SDL_GetRenderLogicalPresentation(ren, &lw, &lh, &mode);
    SDL_BlendMode blend = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(ren, &blend);
    Uint8 cr = 0, cg = 0, cb = 0, ca = 255;
    SDL_GetRenderDrawColor(ren, &cr, &cg, &cb, &ca);
    float sx = 1.f, sy = 1.f;
    SDL_GetRenderScale(ren, &sx, &sy);

    SDL_SetRenderLogicalPresentation(ren, out_w, out_h, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetRenderScale(ren, 1.f, 1.f);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

    PsiiTouchLayout lay;
    psii_touch_layout(&lay, 0.f, 0.f, (float)out_w, (float)out_h,
                      game_out.x, game_out.y, game_out.w, game_out.h);
    int alpha = (int)(psii_touch_opacity() * 255.f + 0.5f);
    if (alpha < 0) alpha = 0;
    if (alpha > 255) alpha = 255;
    const PsiiTouchRect *rects[] = {
        &lay.up, &lay.down, &lay.left, &lay.right, &lay.a, &lay.b, &lay.c, &lay.start
    };
    const char *labels[] = {"^", "v", "<", ">", "A", "B", "C", "Start"};
    for (int i = 0; i < 8; i++) touch_button(rects[i], labels[i], alpha);

    SDL_SetRenderScale(ren, sx, sy);
    SDL_SetRenderDrawBlendMode(ren, blend);
    SDL_SetRenderDrawColor(ren, cr, cg, cb, ca);
    if (mode == SDL_LOGICAL_PRESENTATION_DISABLED)
        SDL_SetRenderLogicalPresentation(ren, out_w, out_h, SDL_LOGICAL_PRESENTATION_DISABLED);
    else
        SDL_SetRenderLogicalPresentation(ren, lw, lh, mode);
}

static uint8_t read_touch(void) {
    if (!touch_controls_visible() || touch_n <= 0 || out_w < 1 || out_h < 1) return 0;
    PsiiTouchLayout lay;
    psii_touch_layout(&lay, 0.f, 0.f, (float)out_w, (float)out_h,
                      game_out.x, game_out.y, game_out.w, game_out.h);
    return psii_touch_bits(&lay, touch_pts, touch_n);
}

static uint8_t read_pad(void) {
    return (uint8_t)(read_keyboard() | read_gamepad() | read_touch());
}

#ifdef __ANDROID__
static int app_paused;
static SDL_Texture *fit_tex;
static int fit_w, fit_h;

static bool SDLCALL lifecycle_watch(void *userdata, SDL_Event *event) {
    (void)userdata;
    if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND || event->type == SDL_EVENT_TERMINATING) {
        psii_save_sram(sram_path);
        psii_window_save(&wcfg);
        if (audio) SDL_PauseAudioStreamDevice(audio);
        app_paused = 1;
    } else if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND) {
        if (audio) {
            SDL_ClearAudioStream(audio);
            SDL_ResumeAudioStreamDevice(audio);
        }
        app_paused = 0;
    }
    return true;
}

static SDL_Rect safe_output_pixels(int ow, int oh) {
    SDL_Rect area = {0, 0, ow, oh};
    SDL_Rect ws;
    int ww = 0, wh = 0;
    if (!SDL_GetWindowSize(win, &ww, &wh) || ww <= 0 || wh <= 0) return area;
    if (!SDL_GetWindowSafeArea(win, &ws) || ws.w <= 0 || ws.h <= 0) return area;
    area.x = (int)((long long)ws.x * ow / ww);
    area.y = (int)((long long)ws.y * oh / wh);
    area.w = (int)((long long)ws.w * ow / ww);
    area.h = (int)((long long)ws.h * oh / wh);
    if (area.x < 0) area.x = 0;
    if (area.y < 0) area.y = 0;
    if (area.x >= ow || area.y >= oh || area.w < 64 || area.h < 64) return (SDL_Rect){0, 0, ow, oh};
    if (area.x + area.w > ow) area.w = ow - area.x;
    if (area.y + area.h > oh) area.h = oh - area.y;
    return area;
}

/* Letterbox or integer-scale the frame inside the safe area.
 * SDL's logical presentation uses the whole render target, so the picture is
 * drawn into a texture the size of the safe area and that texture is blitted
 * there. game_out is the picture in output pixels. The caller draws touch
 * controls over the rest of the window and presents once. */
static void present_android(const SDL_FRect *src, int frame_w, int frame_h) {
    int ow = 0, oh = 0;
    if (!SDL_GetRenderOutputSize(ren, &ow, &oh) || ow < 1 || oh < 1) {
        out_w = 0;
        out_h = 0;
        return;
    }
    out_w = ow;
    out_h = oh;
    SDL_Rect area = safe_output_pixels(ow, oh);
    SDL_RendererLogicalPresentation mode = wcfg.integer_scale
        ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE : SDL_LOGICAL_PRESENTATION_LETTERBOX;
    int drew = 0;
    if (!fit_tex || fit_w != area.w || fit_h != area.h) {
        if (fit_tex) SDL_DestroyTexture(fit_tex);
        fit_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, area.w, area.h);
        fit_w = area.w;
        fit_h = area.h;
        if (fit_tex) SDL_SetTextureScaleMode(fit_tex, SDL_SCALEMODE_NEAREST);
    }
    if (fit_tex && SDL_SetRenderTarget(ren, fit_tex)) {
        SDL_SetRenderLogicalPresentation(ren, frame_w, frame_h, mode);
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_RenderTexture(ren, tex, src, NULL);
        SDL_FRect inner;
        if (!SDL_GetRenderLogicalPresentationRect(ren, &inner))
            inner = (SDL_FRect){0.f, 0.f, (float)area.w, (float)area.h};
        game_out.x = (float)area.x + inner.x;
        game_out.y = (float)area.y + inner.y;
        game_out.w = inner.w;
        game_out.h = inner.h;
        SDL_SetRenderTarget(ren, NULL);
        drew = 1;
    }
    SDL_SetRenderLogicalPresentation(ren, ow, oh, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    if (drew) {
        SDL_FRect dst = {(float)area.x, (float)area.y, (float)area.w, (float)area.h};
        SDL_RenderTexture(ren, fit_tex, NULL, &dst);
    } else {
        SDL_SetRenderLogicalPresentation(ren, frame_w, frame_h, mode);
        SDL_RenderClear(ren);
        SDL_RenderTexture(ren, tex, src, NULL);
        if (!SDL_GetRenderLogicalPresentationRect(ren, &game_out))
            game_out = (SDL_FRect){0.f, 0.f, (float)ow, (float)oh};
    }
}
#endif

void platform_frame(const uint32_t *px, int w, int h) {
    SDL_Event e;
#ifdef __ANDROID__
    while (app_paused) {
        if (!SDL_WaitEventTimeout(&e, 200)) continue;
        if (e.type == SDL_EVENT_QUIT) quit();
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) quit();
    }
#endif
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) quit();
#ifdef __ANDROID__
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_AC_BACK && !e.key.repeat) {
            psii_save_sram(sram_path);
            psii_window_save(&wcfg);
            psii_android_move_to_back();
            continue;
        }
#endif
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
            if (!pad) pad_used = 0;
        }
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode != SDL_SCANCODE_AC_BACK) {
            had_physical_key = 1;
            last_key_ms = SDL_GetTicks();
            touch_is_active = 0;
        }
        if (e.type == SDL_EVENT_FINGER_DOWN) {
            touch_is_active = 1;
            pad_used = 0;
            touch_slot(e.tfinger.fingerID, e.tfinger.x, e.tfinger.y, 1);
        } else if (e.type == SDL_EVENT_FINGER_MOTION) {
            touch_slot(e.tfinger.fingerID, e.tfinger.x, e.tfinger.y, 1);
        } else if (e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED) {
            touch_slot(e.tfinger.fingerID, e.tfinger.x, e.tfinger.y, 0);
        }
        if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
            (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION &&
             (e.gaxis.value > PSII_PAD_DEADZONE || e.gaxis.value < -PSII_PAD_DEADZONE))) {
            pad_used = 1;
            touch_is_active = 0;
        }
    }
    SDL_UpdateTexture(tex, NULL, px, VDP_MAX_W * 4);
    SDL_FRect src = {0, 0, (float)w, (float)h};
#ifdef __ANDROID__
    present_android(&src, w, h);
#else
    SDL_RendererLogicalPresentation mode = wcfg.integer_scale
        ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE : SDL_LOGICAL_PRESENTATION_LETTERBOX;
    SDL_SetRenderLogicalPresentation(ren, w, h, mode);
    SDL_RenderClear(ren);
    SDL_RenderTexture(ren, tex, &src, NULL);
    if (!SDL_GetRenderOutputSize(ren, &out_w, &out_h) || out_w < 1 || out_h < 1) {
        out_w = 0;
        out_h = 0;
    } else if (!SDL_GetRenderLogicalPresentationRect(ren, &game_out)) {
        game_out = (SDL_FRect){0.f, 0.f, (float)out_w, (float)out_h};
    }
#endif
    touch_points_from_fingers();
    draw_touch_controls();
    SDL_RenderPresent(ren);
    bus_pad[0] = read_pad();

    /* 59.92 frames a second */
    Uint64 now = SDL_GetPerformanceCounter();
    if (!next_tick || now > next_tick + freq / 10) next_tick = now;
    next_tick += (Uint64)((double)freq / 59.92);
    if (next_tick > now) SDL_DelayPrecise((Uint64)((double)(next_tick - now) * 1e9 / (double)freq));

    if (SDL_GetTicks() - last_save > 2000) { psii_save_sram(sram_path); last_save = SDL_GetTicks(); }
}

#if defined(__ANDROID__)
#define PSII_DESKTOP_ONLY __attribute__((unused))
#else
#define PSII_DESKTOP_ONLY
#endif

static int opt_fullscreen PSII_DESKTOP_ONLY = -1;
static int opt_scale PSII_DESKTOP_ONLY;

PSII_DESKTOP_ONLY static void usage(FILE *out) {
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

static void load_window(void) {
    PsiiLauncherCfg cfg;
    psii_launcher_cfg_load(&cfg);
    wcfg = cfg.win;
    psii_wide_set(cfg.widescreen);
    psii_touch_set_opacity(wcfg.touch_opacity / 100.f);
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

PSII_DESKTOP_ONLY static void rom_message(char *out, size_t n, const char *where) {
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
PSII_DESKTOP_ONLY static int wait_for_rom(char *out, size_t n, const char *message) {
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
static SDL_AtomicInt pick_state;
static char picked_uri[4096];

static const SDL_DialogFileFilter rom_filters[] = {
    {"Cartridge image", "bin;md"},
    {"All files", "*"},
};

static void SDLCALL on_rom_picked(void *userdata, const char * const *filelist, int filter) {
    (void)userdata;
    (void)filter;
    if (!filelist) { SDL_SetAtomicInt(&pick_state, 4); return; }
    if (!filelist[0] || !filelist[0][0]) { SDL_SetAtomicInt(&pick_state, 3); return; }
    snprintf(picked_uri, sizeof picked_uri, "%s", filelist[0]);
    SDL_SetAtomicInt(&pick_state, 2);
}

static void rom_message_android(char *out, size_t n, const char *where) {
    snprintf(out, n,
        "No ROM found.\n"
        "\n"
        "Choose the cartridge image. It is copied to:\n"
        "  %s\n"
        "\n"
        "This port expects the byte-identical rebuild of the disassembly\n"
        "(SHA-1 0711080e968490a6b8c5fafbb9db3e62ba597231, 786432 bytes),\n"
        "not a raw dump. On a PC, tools/prepare_rom.py checks a dump and\n"
        "writes rom/psii.bin. Copy that file to this phone. A raw .md or\n"
        ".bin can be picked, but this phone does not convert it.\n",
        where);
}

static void draw_message(const char *text) {
    if (!ren) return;
    SDL_SetRenderLogicalPresentation(ren, 760, 340, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    draw_lines(ren, text);
    int ow = 0, oh = 0;
    if (SDL_GetRenderOutputSize(ren, &ow, &oh) && ow > 0 && oh > 0)
        SDL_SetRenderLogicalPresentation(ren, ow, oh, SDL_LOGICAL_PRESENTATION_DISABLED);
}

/* -1 leaves the process, 0 stays. Back goes to the background and does not quit. */
static int android_key(const SDL_Event *e) {
    if (e->type == SDL_EVENT_QUIT) return -1;
    if (e->type == SDL_EVENT_KEY_DOWN && e->key.scancode == SDL_SCANCODE_ESCAPE) return -1;
    if (e->type == SDL_EVENT_KEY_DOWN && e->key.scancode == SDL_SCANCODE_AC_BACK && !e->key.repeat) {
        psii_save_sram(sram_path);
        psii_window_save(&wcfg);
        psii_android_move_to_back();
    }
    return 0;
}

static int wait_for_finger(const char *message) {
    for (;;) {
        draw_message(message);
        SDL_Event e;
        if (!SDL_WaitEventTimeout(&e, 200)) continue;
        if (android_key(&e) < 0) return 0;
        if (app_paused) continue;
        if (e.type == SDL_EVENT_FINGER_DOWN) return 1;
    }
}

static int android_pick(const char *dest, const char *message) {
    char again[4800];
    snprintf(again, sizeof again, "%s\nTap the screen to choose a file.\n", message);
    for (;;) {
        draw_message(message);
        picked_uri[0] = 0;
        SDL_SetAtomicInt(&pick_state, 1);
        SDL_ShowOpenFileDialog(on_rom_picked, NULL, win, rom_filters, 2, NULL, false);
        while (SDL_GetAtomicInt(&pick_state) == 1) {
            SDL_Event e;
            if (!SDL_WaitEventTimeout(&e, 200)) continue;
            if (android_key(&e) < 0) return 0;
            draw_message(message);
        }
        int st = SDL_GetAtomicInt(&pick_state);
        if (st == 2 && psii_android_copy_uri(picked_uri, dest)) return 1;
        const char *why = st == 2
            ? "That file could not be copied.\n\nTap the screen to choose a file.\n"
            : again;
        if (!wait_for_finger(why)) return 0;
    }
}

static int try_stored_rom(const char *where) {
    FILE *f = fopen(where, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long len = ftell(f);
    fclose(f);
    if (len != 786432) {
        fprintf(stderr, "%s: %ld bytes; Phantasy Star II (Rev A) is 786432\n", where, len);
        return 0;
    }
    if (!psii_resolve_save_path(NULL, where, sram_path, sizeof sram_path)) return 0;
    fprintf(stderr, "save: %s\n", sram_path);
    return psii_load(where, sram_path);
}

static int create_game_window(void) {
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN;
    win = SDL_CreateWindow("Phantasy Star II", wcfg.width, wcfg.height, flags);
    ren = win ? SDL_CreateRenderer(win, NULL) : NULL;
    if (!ren) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 0; }
    SDL_SetRenderVSync(ren, 0);
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, VDP_MAX_W, VDP_MAX_H);
    if (!tex) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 0; }
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    return 1;
}

static void open_audio(void) {
    SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, SOUND_RATE};
    audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (audio) SDL_ResumeAudioStreamDevice(audio);
    else fprintf(stderr, "no audio: %s\n", SDL_GetError());
    freq = SDL_GetPerformanceFrequency();
}

static int android_main(void) {
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    if (!ensure_sdl()) return 1;
    SDL_AddEventWatch(lifecycle_watch, NULL);
    const char *root = SDL_GetAndroidInternalStoragePath();
    if (!root || !root[0]) {
        fprintf(stderr, "no Android files directory\n");
        return 1;
    }
    psii_set_storage_root(root);
    char where[4096];
    char message[4600];
    rom_location(where, sizeof where);
    rom_message_android(message, sizeof message, where);
    load_window();
    wcfg.fullscreen = 1;
    fprintf(stderr, "window: fullscreen%s\n", wcfg.integer_scale ? " integer" : "");
    if (!create_game_window()) return 1;
    for (;;) {
        if (try_stored_rom(where)) break;
        fprintf(stderr, "%s", message);
        if (!android_pick(where, message)) return 2;
    }
    open_audio();
    scan_pads();
    psii_run();
    return 0;
}
#endif

#ifdef __ANDROID__
__attribute__((visibility("default")))
#endif
int main(int argc, char **argv) {
#ifdef __ANDROID__
    (void)argc;
    (void)argv;
    return android_main();
#else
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
    load_window();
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
#endif
}
