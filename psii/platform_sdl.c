/* SDL3 front end: window, keyboard, 60 Hz pacing, battery save. */
#include "bus.h"
#include "cheats.h"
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
#include "speed.h"
#include "modern.h"
#include "modern_draw.h"
#include "launcher.h"
#include "quicksave.h"
#ifdef __ANDROID__
#include "platform_android.h"
#endif

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <setjmp.h>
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
static PsiiLauncherCfg cfg;
static jmp_buf game_jmp;
static int in_game;
static int cycle_on;
static int cycle_trips;
static Uint64 start_held_ms;
static SDL_FRect menu_btn;
static int menu_btn_on;
static SDL_FRect ff_btn;
static int ff_btn_on, ff_finger_down;
static SDL_FingerID ff_finger;
static int menu_finger_down;
static SDL_FingerID menu_finger;
static float menu_down_x, menu_down_y;

static void load_cfg(void) {
    psii_launcher_cfg_load(&cfg);
    wcfg = cfg.win;
    psii_wide_set(cfg.widescreen);
    psii_touch_set_opacity(wcfg.touch_opacity / 100.f);
}

static void save_cfg(void) {
    cfg.win = wcfg;
    psii_launcher_cfg_save(&cfg);
}

/* Save, then leave the game loop. Esc still quits the process instead. */
static void return_to_launcher(void) {
    psii_save_sram(sram_path);
    save_cfg();
    if (audio) SDL_ClearAudioStream(audio);
    if (!in_game) return;
    longjmp(game_jmp, 1);
}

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
    save_cfg();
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

/* A mouse click uses the same output pixels as a finger. SDL also synthesizes a mouse event from a touch,
 * and that one is ignored so a tap is not queued twice. */
static int mouse_to_output(float x, float y, float *ox, float *oy) {
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_EVENT_MOUSE_MOTION;
    ev.motion.x = x;
    ev.motion.y = y;
    if (!SDL_ConvertEventToRenderCoordinates(ren, &ev)) return 0;
    int lw = 0, lh = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    SDL_GetRenderLogicalPresentation(ren, &lw, &lh, &mode);
    if (mode != SDL_LOGICAL_PRESENTATION_DISABLED && lw > 0 && lh > 0) {
        SDL_FRect pres;
        if (!SDL_GetRenderLogicalPresentationRect(ren, &pres)) return 0;
        *ox = pres.x + ev.motion.x * pres.w / (float)lw;
        *oy = pres.y + ev.motion.y * pres.h / (float)lh;
        return 1;
    }
    *ox = ev.motion.x;
    *oy = ev.motion.y;
    return 1;
}

static void tap_save_card(float ox, float oy) {
    if (game_out.w < 1.f || game_out.h < 1.f) return;
    int card = psii_modern_slot_hit(game_out.x, game_out.y, game_out.w, game_out.h, ox, oy);
    if (card >= 0) psii_modern_slot_tap(card);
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
    menu_btn_on = 0;
    ff_btn_on = 0;
    {
        SDL_Rect area = safe_output_pixels(out_w, out_h);
        PsiiTouchRect menu;
        menu.w = 112.f;
        menu.h = 52.f;
        menu.x = (float)area.x + (float)area.w - menu.w - 8.f;
        menu.y = (float)area.y + 8.f;
        if (menu.x < (float)area.x) menu.x = (float)area.x;
        touch_button(&menu, "MENU", alpha);
        menu_btn = (SDL_FRect){menu.x, menu.y, menu.w, menu.h};
        menu_btn_on = 1;
        PsiiTouchRect ff = menu;
        ff.x = menu.x - menu.w - 8.f;
        if (ff.x < (float)area.x) ff.x = (float)area.x;
        char label[8];
        snprintf(label, sizeof label, ">> %dx", psii_speed_get());
        touch_button(&ff, label, alpha);
        ff_btn = (SDL_FRect){ff.x, ff.y, ff.w, ff.h};
        ff_btn_on = 1;
    }

    SDL_SetRenderScale(ren, sx, sy);
    SDL_SetRenderDrawBlendMode(ren, blend);
    SDL_SetRenderDrawColor(ren, cr, cg, cb, ca);
    if (mode == SDL_LOGICAL_PRESENTATION_DISABLED)
        SDL_SetRenderLogicalPresentation(ren, out_w, out_h, SDL_LOGICAL_PRESENTATION_DISABLED);
    else
        SDL_SetRenderLogicalPresentation(ren, lw, lh, mode);
}

/* The Modern menus, drawn over the picture in output pixels (as the touch controls are). */
static void draw_modern(void) {
    if (!psii_modern_on() || psii_modern_shown() <= 0.f || out_w < 1 || out_h < 1) return;
    int lw = 0, lh = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    SDL_GetRenderLogicalPresentation(ren, &lw, &lh, &mode);
    float sx = 1.f, sy = 1.f;
    SDL_GetRenderScale(ren, &sx, &sy);
    SDL_SetRenderLogicalPresentation(ren, out_w, out_h, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetRenderScale(ren, 1.f, 1.f);
    psii_modern_draw(ren, &game_out);
    SDL_SetRenderScale(ren, sx, sy);
    if (mode == SDL_LOGICAL_PRESENTATION_DISABLED)
        SDL_SetRenderLogicalPresentation(ren, out_w, out_h, SDL_LOGICAL_PRESENTATION_DISABLED);
    else
        SDL_SetRenderLogicalPresentation(ren, lw, lh, mode);
}

/* ">> 4x" in the corner while fast forward is on (the touch controls say it on their own button). */
static void draw_speed_note(void) {
    int sp = psii_speed_get();
    if (sp <= 1 || touch_controls_visible()) return;
    int lw = 0, lh = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    SDL_GetRenderLogicalPresentation(ren, &lw, &lh, &mode);
    float sx = 1.f, sy = 1.f;
    SDL_GetRenderScale(ren, &sx, &sy);
    float k = mode == SDL_LOGICAL_PRESENTATION_DISABLED && out_h > 0 ? (float)out_h / 224.f : 1.f;
    if (k < 1.f) k = 1.f;
    char t[8];
    snprintf(t, sizeof t, ">> %dx", sp);
    SDL_SetRenderScale(ren, sx * k, sy * k);
    float x = 5.f, y = 5.f;
    if (mode == SDL_LOGICAL_PRESENTATION_DISABLED) {
        SDL_Rect area = safe_output_pixels(out_w, out_h);
        x = (float)area.x / k + 5.f;
        y = (float)area.y / k + 5.f;
    }
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderDebugText(ren, x + 1.f, y + 1.f, t);
    SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
    SDL_RenderDebugText(ren, x, y, t);
    SDL_SetRenderScale(ren, sx, sy);
}

static uint8_t read_touch(void) {
    if (!touch_controls_visible() || touch_n <= 0 || out_w < 1 || out_h < 1) return 0;
    PsiiTouchLayout lay;
    psii_touch_layout(&lay, 0.f, 0.f, (float)out_w, (float)out_h,
                      game_out.x, game_out.y, game_out.w, game_out.h);
    return psii_touch_bits(&lay, touch_pts, touch_n);
}

static uint8_t read_pad(void) {
    return (uint8_t)(read_keyboard() | read_gamepad() | read_touch() | psii_modern_slot_pad());
}

#ifdef __ANDROID__
static int app_paused;
static SDL_Texture *fit_tex;
static int fit_w, fit_h;

static bool SDLCALL lifecycle_watch(void *userdata, SDL_Event *event) {
    (void)userdata;
    if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND || event->type == SDL_EVENT_TERMINATING) {
        psii_save_sram(sram_path);
        save_cfg();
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
            save_cfg();
            psii_android_move_to_back();
            continue;
        }
#endif
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) quit();
#ifndef __ANDROID__
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F10 && !e.key.repeat)
            return_to_launcher();
#endif
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F11) {
            int fs = !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN);
            SDL_SetWindowFullscreen(win, fs);
            wcfg.fullscreen = fs;
        }
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_TAB && !e.key.repeat)
            psii_speed_cycle();
        if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)
            psii_speed_cycle();
        if ((e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F5 && !e.key.repeat) ||
            (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER))
            psii_quicksave_open();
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
            float ox, oy;
            int placed = finger_to_output(e.tfinger.x, e.tfinger.y, &ox, &oy);
            int on_menu = placed && menu_btn_on &&
                          ox >= menu_btn.x && oy >= menu_btn.y &&
                          ox < menu_btn.x + menu_btn.w && oy < menu_btn.y + menu_btn.h;
            int on_ff = placed && ff_btn_on &&
                        ox >= ff_btn.x && oy >= ff_btn.y &&
                        ox < ff_btn.x + ff_btn.w && oy < ff_btn.y + ff_btn.h;
            int on_card = 0;
            if (placed && game_out.w > 0.f)
                on_card = psii_modern_slot_hit(game_out.x, game_out.y, game_out.w, game_out.h, ox, oy) >= 0;
            touch_is_active = 1;
            pad_used = 0;
            if (on_ff) {
                ff_finger_down = 1;
                ff_finger = e.tfinger.fingerID;
                psii_speed_cycle();
            } else if (on_menu) {
                menu_finger_down = 1;
                menu_finger = e.tfinger.fingerID;
                menu_down_x = ox;
                menu_down_y = oy;
            } else if (on_card) {
                tap_save_card(ox, oy);
            } else {
                touch_slot(e.tfinger.fingerID, e.tfinger.x, e.tfinger.y, 1);
            }
        } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT &&
                   e.button.which != SDL_TOUCH_MOUSEID) {
            float ox, oy;
            if (mouse_to_output(e.button.x, e.button.y, &ox, &oy)) tap_save_card(ox, oy);
        } else if (e.type == SDL_EVENT_FINGER_MOTION) {
            if (!(menu_finger_down && e.tfinger.fingerID == menu_finger) &&
                !(ff_finger_down && e.tfinger.fingerID == ff_finger))
                touch_slot(e.tfinger.fingerID, e.tfinger.x, e.tfinger.y, 1);
        } else if (e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED) {
            if (ff_finger_down && e.tfinger.fingerID == ff_finger) {
                ff_finger_down = 0;
            } else if (menu_finger_down && e.tfinger.fingerID == menu_finger) {
                float ox, oy;
                menu_finger_down = 0;
                if (e.type == SDL_EVENT_FINGER_UP &&
                    finger_to_output(e.tfinger.x, e.tfinger.y, &ox, &oy) &&
                    ox - menu_down_x < 12.f && menu_down_x - ox < 12.f &&
                    oy - menu_down_y < 12.f && menu_down_y - oy < 12.f)
                    return_to_launcher();
            } else {
                touch_slot(e.tfinger.fingerID, e.tfinger.x, e.tfinger.y, 0);
            }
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
    draw_modern();
    draw_touch_controls();
    draw_speed_note();
    SDL_RenderPresent(ren);
    bus_pad[0] = read_pad();

    /* 59.92 frames a second */
    Uint64 now = SDL_GetPerformanceCounter();
    if (!next_tick || now > next_tick + freq / 10) next_tick = now;
    next_tick += (Uint64)((double)freq / 59.92);
    if (next_tick > now) SDL_DelayPrecise((Uint64)((double)(next_tick - now) * 1e9 / (double)freq));

    if (SDL_GetTicks() - last_save > 2000) { psii_save_sram(sram_path); last_save = SDL_GetTicks(); }

    if (pad && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START)) {
        Uint64 now = SDL_GetTicks();
        if (!start_held_ms) start_held_ms = now ? now : 1;
        else if (now - start_held_ms >= 1500) {
            start_held_ms = 0;
            return_to_launcher();
        }
    } else {
        start_held_ms = 0;
    }
    if (cycle_on && in_game && frame_count >= 30) {
        cycle_trips++;
        fprintf(stderr, "cycle %d\n", cycle_trips);
        return_to_launcher();
    }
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
        "usage: psii [options] [rom.bin [save.sram]]\n"
        "  --fullscreen     start fullscreen\n"
        "  --windowed       start in a window\n"
        "  --scale N        window is N times 320x224 (N is 1 to 8)\n"
        "  --launcher       open the launcher even when a ROM is given\n"
        "  --play           skip the launcher when a valid ROM is configured\n"
        "  --help           show this text\n"
        "\n"
        "With no ROM, psii opens the launcher. psii ROM [SAVE] starts the game.\n"
        "--launcher overrides --play. A save path overrides the chosen folder\n"
        "for this run. The save file otherwise defaults to\n"
        "$XDG_DATA_HOME/psii-recomp/psii.sram (or ~/.local/share/psii-recomp/).\n"
        "Settings are kept in $XDG_CONFIG_HOME/psii-recomp/config.ini\n"
        "(or ~/.config/psii-recomp/).\n"
        "\n"
        "Launcher: arrows, Enter or C confirms, Esc or X goes back.\n"
        "Mods installs a music pack or a data-only translation. Saves lists\n"
        "each slot with the date it last changed.\n"
        "Game: arrows, Z/X/C = A/B/C, Enter = Start, Esc quits, F10 returns\n"
        "to the launcher, F5 (left shoulder on a pad) saves anywhere on the map, F11 fullscreen, Tab cycles fast forward (1x, 2x, 4x;\n"
        "the music stays at 1x; right shoulder on a pad, the >> button on touch). Hold Start on a pad for 1.5 seconds\n"
        "to return to the launcher.\n"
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

static char boot_note[192];

static int boot_game(const char *rom, const char *save_explicit) {
    if (!rom || !rom[0]) return 0;
    char err[192];
    err[0] = 0;
    if (!psii_boot_prepare(rom, save_explicit, cfg.save_dir, cfg.music_on, cfg.music_pack,
                           cfg.xlat_on, cfg.xlat_patch, sram_path, sizeof sram_path, err, sizeof err)) {
        fprintf(stderr, "%s\n", err[0] ? err : "could not start");
        snprintf(boot_note, sizeof boot_note, "%s", err[0] ? err : "could not start");
        return 0;
    }
    fprintf(stderr, "save: %s\n", sram_path);
    wcfg = cfg.win;
    psii_wide_set(cfg.widescreen);
    psii_touch_set_opacity(wcfg.touch_opacity / 100.f);
    psii_cheat_set_exp(cfg.exp_mult);
    psii_cheat_set_mst(cfg.mst_mult);
    psii_speed_set(1);
    psii_modern_set(cfg.modern_menus);
    if (!psii_load(rom, sram_path)) {
        const char *why = psii_load_error();
        snprintf(boot_note, sizeof boot_note, "%s", why && why[0] ? why : "could not start");
        return 0;
    }
    boot_note[0] = 0;
    return 1;
}

static void play_game(void) {
    in_game = 1;
    if (setjmp(game_jmp) == 0) psii_run();
    in_game = 0;
    psii_unload();
    if (audio) SDL_ClearAudioStream(audio);
    bus_pad[0] = bus_pad[1] = 0;
    start_held_ms = 0;
    menu_finger_down = 0;
}

#ifdef __ANDROID__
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
    load_cfg();
    wcfg.fullscreen = 1;
    cfg.win.fullscreen = 1;
    const char *cy = getenv("PSII_CYCLE");
    cycle_on = cy && cy[0] == '1' && !cy[1];
    fprintf(stderr, "window: fullscreen%s\n", wcfg.integer_scale ? " integer" : "");
    if (!create_game_window()) return 1;
    open_audio();
    scan_pads();
    char session[PSII_CFG_PATH];
    char save_buf[4096];
    session[0] = 0;
    save_buf[0] = 0;
    for (;;) {
        if (cycle_on && cycle_trips >= 10) {
            fprintf(stderr, "cycle ok\n");
            quit();
        }
        PsiiLauncherHost host;
        memset(&host, 0, sizeof host);
        host.win = win;
        host.ren = ren;
        host.android = 1;
        host.show_opacity = 1;
        host.session_rom = session;
        host.session_rom_n = sizeof session;
        host.open_page = PSII_PAGE_MAIN;
        host.auto_start = cycle_on;
        host.pad = &pad;
        if (boot_note[0]) {
            snprintf(host.status, sizeof host.status, "%s", boot_note);
            boot_note[0] = 0;
        }
        int rc = psii_launcher_run(&cfg, &host, save_buf, sizeof save_buf);
        wcfg = cfg.win;
        if (!rc) quit();
        if (!boot_game(session, NULL)) continue;
        play_game();
    }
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
    int want_launcher = 0;
    int want_play = 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--help")) { usage(stdout); return 0; }
        if (!strcmp(a, "--fullscreen")) { opt_fullscreen = 1; continue; }
        if (!strcmp(a, "--windowed")) { opt_fullscreen = 0; continue; }
        if (!strcmp(a, "--launcher")) { want_launcher = 1; continue; }
        if (!strcmp(a, "--play")) { want_play = 1; continue; }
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
    int supplied = rom != NULL;
    load_cfg();
    psii_window_apply(&wcfg, opt_fullscreen, opt_scale);
    cfg.win = wcfg;
    const char *cy = getenv("PSII_CYCLE");
    cycle_on = cy && cy[0] == '1' && !cy[1];
    char session[PSII_CFG_PATH];
    session[0] = 0;
    if (rom && snprintf(session, sizeof session, "%s", rom) >= (int)sizeof session) {
        fprintf(stderr, "ROM path is too long\n");
        return 2;
    }
    int direct = rom && !want_launcher;
    if (!direct && want_play && !want_launcher) {
        char path[4096];
        if (psii_resolve_rom_path(NULL, cfg.rom_path, path, sizeof path) && psii_rom_check(path, NULL, 0) &&
            snprintf(session, sizeof session, "%s", path) < (int)sizeof session)
            direct = 1;
    }
    int open_page = PSII_PAGE_MAIN;
    if (!direct && !rom) {
        char path[4096];
        if (!(psii_resolve_rom_path(NULL, cfg.rom_path, path, sizeof path) && psii_rom_check(path, NULL, 0)))
            open_page = PSII_PAGE_GAME;
    }
    int booted = 0;
    if (direct && !boot_game(session, save_arg)) {
        if (supplied) return 1;
        direct = 0;
        open_page = PSII_PAGE_GAME;
    } else if (direct) {
        booted = 1;
    }
    fprintf(stderr, "window: %dx%d%s\n", wcfg.width, wcfg.height, wcfg.fullscreen ? " fullscreen" : "");
    if (!ensure_sdl()) return 1;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
    if (wcfg.fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
    win = SDL_CreateWindow("Phantasy Star II", wcfg.width, wcfg.height, flags);
    ren = win ? SDL_CreateRenderer(win, NULL) : NULL;
    if (!ren) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_SetRenderVSync(ren, 0);
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, VDP_MAX_W, VDP_MAX_H);
    if (!tex) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, SOUND_RATE};
    audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (audio) SDL_ResumeAudioStreamDevice(audio);
    else fprintf(stderr, "no audio: %s\n", SDL_GetError());
    freq = SDL_GetPerformanceFrequency();
    scan_pads();
    char save_buf[4096];
    save_buf[0] = 0;
    if (save_arg && snprintf(save_buf, sizeof save_buf, "%s", save_arg) >= (int)sizeof save_buf) return 2;
    if (booted) play_game();
    for (;;) {
        if (cycle_on && cycle_trips >= 10) {
            fprintf(stderr, "cycle ok\n");
            quit();
        }
        PsiiLauncherHost host;
        memset(&host, 0, sizeof host);
        host.win = win;
        host.ren = ren;
        host.show_opacity = touchscreen_present();
        host.show_fullscreen = 1;
        host.save_locked = save_arg != NULL;
        host.session_rom = session;
        host.session_rom_n = sizeof session;
        host.open_page = open_page;
        host.auto_start = cycle_on;
        host.pad = &pad;
        if (boot_note[0]) {
            snprintf(host.status, sizeof host.status, "%s", boot_note);
            boot_note[0] = 0;
        }
        int rc = psii_launcher_run(&cfg, &host, save_buf, sizeof save_buf);
        wcfg = cfg.win;
        open_page = PSII_PAGE_MAIN;
        if (!rc) quit();
        if (save_arg) snprintf(save_buf, sizeof save_buf, "%s", save_arg);
        if (!boot_game(session, save_arg)) continue;
        play_game();
    }
#endif
}
