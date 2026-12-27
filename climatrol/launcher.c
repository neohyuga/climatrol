/* Launcher window: one list of rows for the keyboard, a pad, and touch.
 * The choices themselves live in menu.c, which does not know about SDL. */
#include "launcher.h"

#include "bus.h"
#if !defined(__ANDROID__) && !defined(CLIM_SWITCH)
#define CLIM_CONVERTER 1
#include "convert.h"
#endif
#include "launcher_art.h"
#include "padmap.h"
#include "mods.h"
#include "platform_android.h"
#include "run.h"
#include "touch.h"
#include "userdir.h"
#include "wide.h"
#include "battler.h"

#ifndef CLIM_SWITCH
#include <SDL3/SDL_dialog.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_text(char *dst, size_t n, const char *s) {
    if (!s) s = "";
    snprintf(dst, n, "%s", s);
}

/* A texture from bytes R, G, B, A, to be shown with its pixels enlarged. */
static SDL_Texture *make_texture(SDL_Renderer *ren, const unsigned char *px, int w, int h) {
    SDL_Surface *surf = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (!surf) return NULL;
    if (!SDL_LockSurface(surf)) { SDL_DestroySurface(surf); return NULL; }
    for (int y = 0; y < h; y++)
        memcpy((unsigned char *)surf->pixels + (size_t)y * (size_t)surf->pitch, px + (size_t)y * (size_t)w * 4, (size_t)w * 4);
    SDL_UnlockSurface(surf);
    SDL_Texture *tex = SDL_CreateTextureFromSurface(ren, surf);
    SDL_DestroySurface(surf);
    if (!tex) return NULL;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    return tex;
}

static SDL_Texture *font_tex;
static unsigned char font_advance[95];

static void font_init(SDL_Renderer *ren) {
    if (font_tex || !ren) return;
    static unsigned char px[CLIM_FONT_W * CLIM_FONT_H * 4];
    clim_art_font(px, font_advance);
    font_tex = make_texture(ren, px, CLIM_FONT_W, CLIM_FONT_H);
}

static int glyph_of(unsigned char c) { return (c < 32 || c > 126) ? '?' - 32 : c - 32; }

/* size is the output pixels in one font pixel. */
static float text_width(const char *s, int size) {
    int w = 0;
    for (const unsigned char *p = (const unsigned char *)s; p && *p; p++) w += font_advance[glyph_of(*p)];
    return (float)(w * size);
}

static void draw_text(SDL_Renderer *ren, float x, float y, int size, const char *s, SDL_Color c) {
    if (!s || !font_tex) return;
    SDL_SetTextureColorMod(font_tex, c.r, c.g, c.b);
    float pen = x;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        int g = glyph_of(*p);
        SDL_FRect src = {(float)(g % 16 * CLIM_FONT_CELL_W), (float)(g / 16 * CLIM_FONT_CELL_H),
                         (float)CLIM_FONT_CELL_W, (float)CLIM_FONT_CELL_H};
        SDL_FRect dst = {pen, y, src.w * (float)size, src.h * (float)size};
        SDL_RenderTexture(ren, font_tex, &src, &dst);
        pen += (float)(font_advance[g] * size);
    }
}

/* The picture behind the menu, one of its pixels to each pixel of the menu. */
static SDL_Texture *back_tex;
static int back_w, back_h_px;

static void draw_background(SDL_Renderer *ren, int ow, int oh, int unit) {
    int w = (ow + unit - 1) / unit;
    int h = (oh + unit - 1) / unit;
    if (!back_tex || w != back_w || h != back_h_px) {
        unsigned char *px = malloc((size_t)w * (size_t)h * 4);
        if (px) {
            clim_art_background(px, w, h);
            if (back_tex) SDL_DestroyTexture(back_tex);
            back_tex = make_texture(ren, px, w, h);
            back_w = w;
            back_h_px = h;
            free(px);
        }
    }
    if (back_tex) {
        SDL_FRect all = {0.f, 0.f, (float)(w * unit), (float)(h * unit)};
        SDL_RenderTexture(ren, back_tex, NULL, &all);
    }
}

/* The main page's heading, made again only when its words change. size is the output pixels in one of its pixels. */
static SDL_Texture *title_tex;
static char title_of[64];
static int title_w, title_h;

static void draw_title(SDL_Renderer *ren, float x, float y, int size, const char *s) {
    if (!title_tex || strncmp(title_of, s, sizeof title_of - 1) != 0) {
        SDL_snprintf(title_of, sizeof title_of, "%s", s);
        clim_art_title_size(title_of, &title_w, &title_h);
        unsigned char *px = malloc((size_t)title_w * (size_t)title_h * 4);
        if (!px) return;
        clim_art_title(title_of, px);
        if (title_tex) SDL_DestroyTexture(title_tex);
        title_tex = make_texture(ren, px, title_w, title_h);
        free(px);
    }
    if (title_tex) {
        float pad = (float)(CLIM_TITLE_PAD * size);
        SDL_FRect at = {x - pad, y - pad, (float)(title_w * size), (float)(title_h * size)};
        SDL_RenderTexture(ren, title_tex, NULL, &at);
    }
}

/* The game's colours. */
static const SDL_Color C_WINDOW = {0, 0, 145, 255};
static const SDL_Color C_LIGHT = {182, 182, 182, 255};
static const SDL_Color C_MID = {145, 145, 145, 255};
static const SDL_Color C_WHITE = {255, 255, 255, 255};
static const SDL_Color C_YELLOW = {255, 255, 36, 255};
static const SDL_Color C_DIM = {109, 109, 182, 255};
static const SDL_Color C_RED = {218, 0, 0, 255};
static const SDL_Color C_SHADOW = {0, 0, 36, 255};

static void fill(SDL_Renderer *ren, float x, float y, float w, float h, SDL_Color c) {
    SDL_FRect r = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, 255);
    SDL_RenderFillRect(ren, &r);
}

/* A window like the game's: blue, in a frame three pixels deep, lit from the top. u is one of its pixels. */
static void draw_window(SDL_Renderer *ren, float x, float y, float w, float h, float u) {
    fill(ren, x, y, w, h, C_MID);
    fill(ren, x + u, y, w - u, u, C_WHITE);
    fill(ren, x + u, y + u, w - 2 * u, h - 2 * u, C_LIGHT);
    fill(ren, x + 2 * u, y + 2 * u, w - 4 * u, h - 4 * u, C_WHITE);
    fill(ren, x + 3 * u, y + 2 * u, w - 6 * u, u, C_MID);
    fill(ren, x + 3 * u, y + 3 * u, w - 6 * u, h - 6 * u, C_WINDOW);
}

/* The game's cursor: a small key, red on the row in focus. 14 x 8 pixels. */
static void draw_cursor(SDL_Renderer *ren, float x, float y, float u, int on) {
    fill(ren, x, y, 14 * u, 8 * u, C_LIGHT);
    fill(ren, x, y, 13 * u, u, C_WHITE);
    fill(ren, x, y, u, 7 * u, C_WHITE);
    fill(ren, x + 2 * u, y + 2 * u, 11 * u, 5 * u, C_MID);
    fill(ren, x + 2 * u, y + 2 * u, 10 * u, 4 * u, on ? C_RED : C_WINDOW);
    if (on) fill(ren, x + 3 * u, y + 3 * u, 2 * u, u, C_WHITE);
}

static SDL_Rect content_rect(SDL_Window *win, SDL_Renderer *ren) {
    int ow = 0, oh = 0;
    SDL_Rect area = {0, 0, 960, 672};
    if (!SDL_GetRenderOutputSize(ren, &ow, &oh) || ow < 1 || oh < 1) return area;
    area = (SDL_Rect){0, 0, ow, oh};
    SDL_Rect ws;
    int ww = 0, wh = 0;
    if (SDL_GetWindowSize(win, &ww, &wh) && ww > 0 && wh > 0 &&
        SDL_GetWindowSafeArea(win, &ws) && ws.w > 0 && ws.h > 0) {
        SDL_Rect s;
        s.x = (int)((long long)ws.x * ow / ww);
        s.y = (int)((long long)ws.y * oh / wh);
        s.w = (int)((long long)ws.w * ow / ww);
        s.h = (int)((long long)ws.h * oh / wh);
        if (s.x >= 0 && s.y >= 0 && s.w >= 64 && s.h >= 64 && s.x < ow && s.y < oh) {
            if (s.x + s.w > ow) s.w = ow - s.x;
            if (s.y + s.h > oh) s.h = oh - s.y;
            area = s;
        }
    }
    int m = area.w / 40;
    if (m < 12) m = 12;
    if (m > 40) m = 40;
    if (area.w > m * 2 + 80) { area.x += m; area.w -= m * 2; }
    if (area.h > m * 2 + 80) { area.y += m; area.h -= m * 2; }
    return area;
}

static int current_rom(const ClimLauncherCfg *cfg, const ClimLauncherHost *host, char *out, size_t n) {
#ifdef __ANDROID__
    (void)cfg;
    (void)host;
    return clim_resolve_rom_path(NULL, NULL, out, n);
#else
    if (host->session_rom && host->session_rom[0]) {
        int wrote = snprintf(out, n, "%s", host->session_rom);
        return wrote > 0 && (size_t)wrote < n;
    }
    return clim_resolve_rom_path(NULL, cfg->rom_path, out, n);
#endif
}

static void show_tail(char *dst, size_t n, const char *path) {
    if (!path || !path[0]) {
        copy_text(dst, n, "(none)");
        return;
    }
    size_t len = strlen(path);
    if (len + 1 <= n) {
        memcpy(dst, path, len + 1);
        return;
    }
    const char *tail = path + len - (n - 4);
    snprintf(dst, n, "...%s", tail);
}

static void refresh_facts(ClimMenuFacts *f, ClimLauncherCfg *cfg, ClimLauncherHost *host) {
    memset(f, 0, sizeof *f);
    f->android = host->android;
    f->show_opacity = host->show_opacity;
    f->show_fullscreen = host->show_fullscreen;
    f->save_locked = host->save_locked;
#ifdef CLIM_SWITCH
    f->no_dialogs = 1;
#endif
#ifdef CLIM_VERSION
    copy_text(f->version, sizeof f->version, CLIM_VERSION);
#else
    copy_text(f->version, sizeof f->version, "dev");
#endif
    char rom[4096];
    rom[0] = 0;
    if (!current_rom(cfg, host, rom, sizeof rom)) {
        copy_text(f->rom_shown, sizeof f->rom_shown, "(none)");
        copy_text(f->start_why, sizeof f->start_why, "Choose a ROM in Settings.");
    } else {
        show_tail(f->rom_shown, sizeof f->rom_shown, rom);
        char why[192];
        f->start_ok = clim_rom_check(rom, why, sizeof why);
        if (!f->start_ok) copy_text(f->start_why, sizeof f->start_why, why);
    }
    char save[4096];
    save[0] = 0;
    if (!clim_resolve_save_path_in(NULL, rom[0] ? rom : NULL, host->android ? NULL : cfg->save_dir,
                                   save, sizeof save))
        save[0] = 0;
    show_tail(f->save_shown, sizeof f->save_shown, save);
    f->save_exists = clim_save_file_ok(save);
    f->nmusic = clim_mods_list(f->music_name, CLIM_MENU_PACKS);
    if (host->status[0]) copy_text(f->status, sizeof f->status, host->status);
}

/* The command-line save path replaces the folder for this run. */
static void apply_locked_save(ClimMenuFacts *f, const char *locked) {
    if (!locked || !locked[0]) return;
    show_tail(f->save_shown, sizeof f->save_shown, locked);
    f->save_exists = clim_save_file_ok(locked);
    f->save_locked = 1;
}

#ifndef CLIM_SWITCH
static SDL_AtomicInt dialog_state;
static char dialog_path[4096];

static void SDLCALL on_dialog(void *userdata, const char * const *filelist, int filter) {
    (void)userdata;
    (void)filter;
    if (!filelist) { SDL_SetAtomicInt(&dialog_state, 4); return; }
    if (!filelist[0] || !filelist[0][0]) { SDL_SetAtomicInt(&dialog_state, 3); return; }
    snprintf(dialog_path, sizeof dialog_path, "%s", filelist[0]);
    SDL_SetAtomicInt(&dialog_state, 2);
}

static const SDL_DialogFileFilter rom_filters[] = {
    {"Cartridge image", "bin;md"},
    {"All files", "*"},
};

#ifdef __ANDROID__
static const SDL_DialogFileFilter music_filters[] = {
    {"Music pack", "zip;wav"},
    {"All files", "*"},
};
#endif

static int pump_dialog(SDL_Renderer *ren, void (*redraw)(void *), void *redraw_ud) {
    while (SDL_GetAtomicInt(&dialog_state) == 1) {
        if (redraw) redraw(redraw_ud);
        SDL_Event e;
        if (!SDL_WaitEventTimeout(&e, 50)) continue;
        if (e.type == SDL_EVENT_QUIT) return -1;
    }
    return SDL_GetAtomicInt(&dialog_state);
}
#else
/* No dialogs on a console. Settings > ROM steps through the cartridge images on the SD card instead. */
#define ROM_DIR "/switch/climatrol/roms"
#define ROM_MAX 24
static int rom_candidates(char list[][256]) {
    int n = 0;
    char dflt[256];
    if (clim_resolve_rom_path(NULL, NULL, dflt, sizeof dflt) && clim_rom_check(dflt, NULL, 0))
        snprintf(list[n++], 256, "%s", dflt);
    DIR *d = opendir(ROM_DIR);
    struct dirent *ent;
    while (d && (ent = readdir(d)) && n < ROM_MAX) {
        size_t len = strlen(ent->d_name);
        if (len < 4 || (strcmp(ent->d_name + len - 4, ".bin") && strcmp(ent->d_name + len - 3, ".md"))) continue;
        char path[256];
        if (snprintf(path, sizeof path, "%s/%s", ROM_DIR, ent->d_name) >= (int)sizeof path) continue;
        if (clim_rom_check(path, NULL, 0)) snprintf(list[n++], 256, "%s", path);
    }
    if (d) closedir(d);
    return n;
}
#endif

static int begin_start(ClimLauncherCfg *cfg, ClimLauncherHost *host, const ClimMenuFacts *f,
                       char *save_out, size_t save_n) {
    char rom[4096];
    if (!f->start_ok || !current_rom(cfg, host, rom, sizeof rom)) return 0;
    const char *explicit = NULL;
    if (host->save_locked && save_out && save_out[0]) explicit = save_out;
    char save[4096];
    char err[192];
    err[0] = 0;
    if (!clim_boot_prepare(rom, explicit, host->android ? NULL : cfg->save_dir,
                           cfg->music_on, cfg->music_pack, save, sizeof save, err, sizeof err)) {
        copy_text(host->status, sizeof host->status, err[0] ? err : "Could not start.");
        return 0;
    }
    if (save_out && snprintf(save_out, save_n, "%s", save) >= (int)save_n) return 0;
    if (host->session_rom && snprintf(host->session_rom, host->session_rom_n, "%s", rom) >= (int)host->session_rom_n)
        return 0;
    host->status[0] = 0;
    return 1;
}

typedef struct {
    SDL_Renderer *ren;
    SDL_Window *win;
    ClimMenu *menu;
    ClimMenuFacts *facts;
    int unit;                         /* screen pixels in one pixel of the menu */
    int scroll;
    SDL_FRect rows[CLIM_MENU_ROWS];
    SDL_FRect back;
    int back_on;
    int back_hover;                   /* the mouse is over Back */
    SDL_Rect area;
    int row_h;
    int no_present;                   /* drawing as the background of the quit question */
} Draw;

/* The note under the list, wrapped at spaces to at most 6 lines. With draw off, only counts the lines. */
static int note_lines(Draw *d, float x, float y, float max_w, int draw) {
    const char *s = d->menu->note;
    int u = d->unit;
    int lines = 0;
    while (lines < 6 && *s) {
        char line[160];
        int n = 0, space = 0;
        while (s[n] && n < (int)sizeof line - 1) {
            line[n] = s[n];
            line[n + 1] = 0;
            if (text_width(line, u) > max_w) break;
            if (s[n] == ' ') space = n;
            n++;
        }
        if (s[n] && space > 0) n = space;
        if (n == 0) n = 1;
        memcpy(line, s, (size_t)n);
        line[n] = 0;
        s += n;
        while (*s == ' ') s++;
        if (draw) draw_text(d->ren, x, y + (float)(lines * 12 * u), u, line, C_WHITE);
        lines++;
    }
    return lines;
}

/* s, or its end after "..." when it is wider than max_w: the file name matters more than the folders. */
static const char *fit_tail(const char *s, int size, float max_w, char *buf, size_t n) {
    if (text_width(s, size) <= max_w) return s;
    for (const char *p = s + 1; *p; p++) {
        snprintf(buf, n, "...%s", p);
        if (text_width(buf, size) <= max_w) return buf;
    }
    return "";
}

/* The choices of a row that the game would list side by side, the one in use in yellow. */
static int choices_of(const ClimMenuRow *r, const char *out[3]) {
    int n = 0;
    if (r->id == CLIM_ROW_WIDE) {
        out[n++] = "Off";
        out[n++] = "16:9";
        out[n++] = "21:9";
    } else if (r->id == CLIM_ROW_BATTLE_DETAIL || r->id == CLIM_ROW_INTEGER || r->id == CLIM_ROW_FULL) {
        out[n++] = "On";
        out[n++] = "Off";
    } else if (r->id == CLIM_ROW_BUTTONS) {
        out[n++] = "Standard";
        out[n++] = "Nintendo";
    }
    return n;
}

#define ROW_TEXT_X 22          /* where a row's label starts, past the cursor */

/* The width a row needs to show all of its value, in font pixels. */
static int row_need(const ClimMenuRow *r) {
    const char *list[3];
    int n = choices_of(r, list);
    int value = (int)text_width(r->value, 1);
    if (n) {
        value = 0;
        for (int i = 0; i < n; i++) value += (int)text_width(list[i], 1) + 10;
    }
    return ROW_TEXT_X + (int)text_width(r->label, 1) + 16 + value + 18;
}

static void draw_row(Draw *d, const ClimMenuRow *r, SDL_FRect box, int on) {
    SDL_Renderer *ren = d->ren;
    int u = d->unit;
    float fu = (float)u;
    float ty = box.y + (box.h - 7.f * fu) * 0.5f;
    float tx = box.x + ROW_TEXT_X * fu;
    float right = box.x + box.w - 4.f * fu;

    if (!r->info) draw_cursor(ren, box.x + 3.f * fu, box.y + (box.h - 8.f * fu) * 0.5f, fu, on);
    SDL_Color label = r->info ? C_MID : r->enabled ? C_WHITE : C_DIM;
    draw_text(ren, tx, ty, u, r->label, label);
    float room = right - (tx + text_width(r->label, u)) - 10.f * fu;

    int opens = !r->info && r->enabled && (r->id == CLIM_ROW_SETTINGS || r->id == CLIM_ROW_ROM ||
                                           r->id == CLIM_ROW_SAVE || r->id == CLIM_ROW_MUSIC_ADD ||
                                           r->id == CLIM_ROW_MUSIC_CONVERT);
    if (opens) {
        float aw = text_width(">", u);
        draw_text(ren, right - aw, ty, u, ">", on ? C_YELLOW : C_WHITE);
        right -= aw + 6.f * fu;
        room -= aw + 6.f * fu;
    }

    const char *list[3];
    int n = r->info ? 0 : choices_of(r, list);
    if (n) {
        float all = 0.f;
        for (int i = 0; i < n; i++) all += text_width(list[i], u) + (i ? 10.f * fu : 0.f);
        if (all <= room) {
            float x = right - all;
            for (int i = 0; i < n; i++) {
                draw_text(ren, x, ty, u, list[i], strcmp(list[i], r->value) == 0 ? C_YELLOW : C_WHITE);
                x += text_width(list[i], u) + 10.f * fu;
            }
            return;
        }
    }
    if (!r->value[0]) return;
    /* arrows on a row that steps through more values than are listed */
    int steps = on && r->enabled && !r->info && !opens &&
                (r->id == CLIM_ROW_MUSIC || r->id == CLIM_ROW_OPACITY || n);
    float arrow = steps ? text_width("<", u) + 3.f * fu : 0.f;
    char buf[200];
    const char *v = fit_tail(r->value, u, room - arrow * 2.f, buf, sizeof buf);
    float vx = right - arrow - text_width(v, u);
    SDL_Color value = !r->enabled ? C_DIM : r->info ? C_WHITE : C_YELLOW;
    draw_text(ren, vx, ty, u, v, value);
    if (steps) {
        draw_text(ren, vx - arrow, ty, u, "<", C_WHITE);
        draw_text(ren, right - text_width(">", u) + u, ty, u, ">", C_WHITE);
    }
}

/* A small triangle, pointing up or down: there is more of the list that way. */
static void draw_more(SDL_Renderer *ren, float x, float y, float u, int down) {
    for (int i = 0; i < 3; i++) {
        int half = down ? 2 - i : i;
        fill(ren, x - (float)half * u, y + (float)i * u, (float)(half * 2 + 1) * u, u, C_WHITE);
    }
}

static void paint(Draw *d) {
    SDL_Renderer *ren = d->ren;
    int ow = 0, oh = 0;
    if (!SDL_GetRenderOutputSize(ren, &ow, &oh) || ow < 1 || oh < 1) return;
    SDL_SetRenderLogicalPresentation(ren, ow, oh, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetRenderScale(ren, 1.f, 1.f);
    SDL_SetRenderDrawColor(ren, 0, 0, 36, 255);
    SDL_RenderClear(ren);
    int u = d->unit;
    float fu = (float)u;
    draw_background(ren, ow, oh, u);
    d->area = content_rect(d->win, ren);
    const SDL_Rect a = d->area;
    int main_page = d->menu->page == CLIM_PAGE_MAIN;

    /* As narrow as the page allows, so that the tower stays in view, but as wide as a long path needs. */
    int need = main_page ? 176 : 232;
    for (int i = 0; i < d->menu->nrows; i++) {
        int w = row_need(&d->menu->rows[i]) + 14;
        if (w > need) need = w;
    }
    int col_w = need * u;
    if (col_w > a.w) col_w = a.w;
    if (a.w < a.h && col_w < a.w) col_w = a.w;    /* a tall screen: use all of it */

    int head_h = (main_page ? 48 : 30) * u;
    int foot_h = 20 * u;
    int lines = d->menu->note[0] ? note_lines(d, 0.f, 0.f, (float)(col_w - 16 * u), 0) : 0;
    int note_h = lines ? (lines * 12 + 12) * u : 0;

    int room = a.h - head_h - foot_h - note_h - 16 * u;
    int visible = room / d->row_h;
    if (visible > d->menu->nrows) visible = d->menu->nrows;
    if (visible < 1) visible = 1;
    int focus = d->menu->focus;
    if (focus >= 0) {
        if (focus < d->scroll) d->scroll = focus;
        if (focus >= d->scroll + visible) d->scroll = focus - visible + 1;
        /* Info rows cannot take the focus: on the last row that can, show what follows it. */
        int last = focus + 1;
        while (last < d->menu->nrows && d->menu->rows[last].info) last++;
        if (last == d->menu->nrows && d->menu->nrows - visible <= focus && d->menu->nrows > visible)
            d->scroll = d->menu->nrows - visible;
    }
    if (d->scroll < 0) d->scroll = 0;
    if (d->scroll > d->menu->nrows - visible) d->scroll = d->menu->nrows - visible;
    if (d->scroll < 0) d->scroll = 0;

    /* title */
    float x0 = (float)a.x, y0 = (float)a.y;
    if (main_page) {
        draw_title(ren, x0, y0, u, d->menu->title);
        draw_text(ren, x0 + fu, y0 + 29 * fu, u, "PHANTASY STAR II", C_SHADOW);
        draw_text(ren, x0, y0 + 28 * fu, u, "PHANTASY STAR II", C_YELLOW);
    } else {
        draw_window(ren, x0, y0, text_width(d->menu->title, u) + 24 * fu, 24 * fu, fu);
        draw_text(ren, x0 + 12 * fu, y0 + 8 * fu, u, d->menu->title, C_WHITE);
    }

    /* the window with the list */
    float card_y = y0 + (float)head_h;
    float card_h = (float)(visible * d->row_h) + 16 * fu;
    draw_window(ren, x0, card_y, (float)col_w, card_h, fu);
    for (int i = 0; i < CLIM_MENU_ROWS; i++) d->rows[i] = (SDL_FRect){0, 0, 0, 0};
    for (int i = d->scroll; i < d->menu->nrows && i < d->scroll + visible; i++) {
        float y = card_y + 8 * fu + (float)((i - d->scroll) * d->row_h);
        SDL_FRect box = {x0 + 5 * fu, y, (float)col_w - 10 * fu, (float)d->row_h};
        d->rows[i] = box;
        draw_row(d, &d->menu->rows[i], box, i == focus);
    }
    if (d->scroll > 0) draw_more(ren, x0 + (float)col_w * 0.5f, card_y + 4 * fu, fu, 0);
    if (d->scroll + visible < d->menu->nrows) draw_more(ren, x0 + (float)col_w * 0.5f, card_y + card_h - 7 * fu, fu, 1);

    /* the note, in a window of its own, as the game says things */
    if (note_h) {
        draw_window(ren, x0, card_y + card_h, (float)col_w, (float)note_h, fu);
        note_lines(d, x0 + 8 * fu, card_y + card_h + 7 * fu, (float)col_w - 16 * fu, 1);
    }

    /* the foot: Back, and what the buttons do */
    float fh = 18 * fu;
    float fy = (float)(a.y + a.h) - fh;
    d->back_on = !main_page;
    if (d->back_on) {
#if defined(__ANDROID__)
        const char *label = "Back";
#elif defined(CLIM_SWITCH)
        const char *label = "Back (B)";
#else
        const char *label = "Back (Esc)";
#endif
        d->back = (SDL_FRect){x0, fy, text_width(label, u) + 34 * fu, fh};
        draw_window(ren, d->back.x, d->back.y, d->back.w, d->back.h, fu);
        draw_cursor(ren, x0 + 7 * fu, fy + 5 * fu, fu, d->back_hover);
        draw_text(ren, x0 + 26 * fu, fy + 5.5f * fu, u, label, C_WHITE);
    }
#ifndef __ANDROID__
#ifdef CLIM_SWITCH
    const char *hint = "A Select   Left/Right Change";
#else
    const char *hint = "Enter Select   Left/Right Change";
#endif
    float hw = text_width(hint, u);
    float hx = (float)(a.x + a.w) - hw;
    if (!d->back_on || hx > d->back.x + d->back.w + 8 * fu) {
        fill(ren, hx - 4 * fu, fy + 3 * fu, hw + 7 * fu, 13 * fu, C_SHADOW);
        draw_text(ren, hx, fy + 6 * fu, u, hint, C_LIGHT);
    }
#endif
    if (!d->no_present) SDL_RenderPresent(ren);
}

static int hit_row(const Draw *d, float x, float y) {
    for (int i = 0; i < d->menu->nrows; i++) {
        const SDL_FRect *r = &d->rows[i];
        if (r->w <= 0) continue;
        if (x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h) return i;
    }
    return -1;
}

static int event_xy(SDL_Renderer *ren, SDL_Event *e, float *x, float *y) {
    if (!SDL_ConvertEventToRenderCoordinates(ren, e)) return 0;
    *x = e->tfinger.x;
    *y = e->tfinger.y;
    return 1;
}

static void accept_dir(ClimLauncherCfg *cfg, const char *dir) {
    if (!dir || strlen(dir) >= sizeof cfg->save_dir) return;
    copy_text(cfg->save_dir, sizeof cfg->save_dir, dir);
    clim_launcher_cfg_save(cfg);
}

static int remember_rom(ClimLauncherCfg *cfg, ClimLauncherHost *host, const char *path) {
    char why[192];
    if (!clim_rom_check(path, why, sizeof why)) {
        copy_text(host->status, sizeof host->status, why);
        return 0;
    }
    if (strlen(path) >= host->session_rom_n || strlen(path) >= sizeof cfg->rom_path) {
        copy_text(host->status, sizeof host->status, "That path is too long.");
        return 0;
    }
#ifndef __ANDROID__
    copy_text(cfg->rom_path, sizeof cfg->rom_path, path);
    clim_launcher_cfg_save(cfg);
#endif
    copy_text(host->session_rom, host->session_rom_n, path);
    host->status[0] = 0;
    return 1;
}

#ifdef __ANDROID__
static int take_android_rom(ClimLauncherCfg *cfg, ClimLauncherHost *host, const char *uri) {
    char dest[4096], tmp[4096], why[192];
    why[0] = 0;
    if (!clim_resolve_rom_path(NULL, NULL, dest, sizeof dest)) return 0;
    snprintf(tmp, sizeof tmp, "%s.tmp", dest);
    if (!clim_android_copy_uri(uri, tmp)) {
        copy_text(host->status, sizeof host->status, "That file could not be copied.");
        remove(tmp);
        return 0;
    }
    if (!clim_rom_check(tmp, why, sizeof why)) {
        copy_text(host->status, sizeof host->status, why);
        remove(tmp);
        return 0;
    }
    if (rename(tmp, dest) != 0) {
        copy_text(host->status, sizeof host->status, "That file could not be copied.");
        remove(tmp);
        return 0;
    }
    return remember_rom(cfg, host, dest);
}
#endif

/* One pixel of the menu is this many of the screen's: about the game's own 320 x 224 on a small window. */
static void size_rows(Draw *d) {
    int ow = 0, oh = 0;
    SDL_GetRenderOutputSize(d->ren, &ow, &oh);
    int unit = oh / 224;
    if (unit > ow / 232) unit = ow / 232;
    if (unit < 1) unit = 1;
    d->unit = unit;
#ifdef __ANDROID__
    d->row_h = 20 * unit;             /* room for a finger */
#else
    d->row_h = 16 * unit;
#endif
}

/* The pad as Genesis buttons, the way the launcher reads it. */
static uint8_t pad_bits(SDL_Gamepad **slot, int swap) {
    ClimPad in = {0};
#ifdef CLIM_SWITCH
    (void)slot;
    (void)swap;
    if (!clim_switch_pad(&in)) return 0;
#else
    if (!slot || !*slot) return 0;
    SDL_Gamepad *pad = *slot;
    in.west = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_WEST);
    in.south = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH);
    in.east = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_EAST);
    in.north = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_NORTH);
    in.start = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START);
    in.up = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP);
    in.down = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    in.left = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    in.right = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    in.axis_x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
    in.axis_y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
    if (swap) clim_pad_swap(&in);
#endif
    return clim_map_pad(&in);
}

int clim_confirm(SDL_Renderer *ren, SDL_Gamepad **pad, int swap_buttons, void (*back)(void *), void *back_ud,
                 const char *question, const char *line1, const char *line2, const char *stay, const char *go) {
    font_init(ren);
    int choice = 0, answer = -1;
    uint8_t prev = 0xFF;              /* nothing counts until it is let go: the buttons that asked are still down */
    SDL_FRect opt[2] = {{0, 0, 0, 0}, {0, 0, 0, 0}};
    const char *label[2] = {stay, go};

    while (answer < 0) {
        if (back) back(back_ud);
        int ow = 0, oh = 0;
        SDL_GetRenderOutputSize(ren, &ow, &oh);
        SDL_SetRenderLogicalPresentation(ren, ow, oh, SDL_LOGICAL_PRESENTATION_DISABLED);
        SDL_SetRenderScale(ren, 1.f, 1.f);
        int u = oh / 224;
        if (u > ow / 232) u = ow / 232;
        if (u < 1) u = 1;
        float fu = (float)u;
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 160);
        SDL_FRect all = {0.f, 0.f, (float)ow, (float)oh};
        SDL_RenderFillRect(ren, &all);
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);

        float tw = text_width(question, u);
        if (line1 && text_width(line1, u) > tw) tw = text_width(line1, u);
        if (line2 && text_width(line2, u) > tw) tw = text_width(line2, u);
        float w = tw + 32 * fu;
        if (w < 180 * fu) w = 180 * fu;
        int lines = (line1 ? 1 : 0) + (line2 ? 1 : 0);
        float h = (float)(24 + lines * 12 + (lines ? 6 : 0) + 2 * 18 + 10) * fu;
        float x = (float)(int)(((float)ow - w) / 2), y = (float)(int)(((float)oh - h) / 2);
        draw_window(ren, x, y, w, h, fu);
        float ty = y + 12 * fu;
        draw_text(ren, x + (w - text_width(question, u)) / 2, ty, u, question, C_YELLOW);
        ty += 18 * fu;
        if (line1) { draw_text(ren, x + (w - text_width(line1, u)) / 2, ty, u, line1, C_WHITE); ty += 12 * fu; }
        if (line2) { draw_text(ren, x + (w - text_width(line2, u)) / 2, ty, u, line2, C_WHITE); ty += 12 * fu; }
        if (lines) ty += 6 * fu;
        for (int i = 0; i < 2; i++) {
            opt[i] = (SDL_FRect){x + 8 * fu, ty, w - 16 * fu, 18 * fu};
            draw_cursor(ren, x + 24 * fu, ty + 5 * fu, fu, choice == i);
            draw_text(ren, x + 46 * fu, ty + 5 * fu, u, label[i], C_WHITE);
            ty += 18 * fu;
        }
        SDL_RenderPresent(ren);

        SDL_Event e;
        while (answer < 0 && SDL_PollEvent(&e)) {
            /* a second close or ESC does not answer "yes" for the player */
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                SDL_Scancode sc = CLIM_KEY_SCANCODE(e);
                if (sc == SDL_SCANCODE_UP || sc == SDL_SCANCODE_LEFT) choice = 0;
                else if (sc == SDL_SCANCODE_DOWN || sc == SDL_SCANCODE_RIGHT) choice = 1;
                else if (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER || sc == SDL_SCANCODE_C) answer = choice;
                else if (sc == SDL_SCANCODE_ESCAPE || sc == SDL_SCANCODE_X || sc == SDL_SCANCODE_AC_BACK) answer = 0;
            }
            int hit = -1, press = 0;
            float px = 0, py = 0;
            if (e.type == SDL_EVENT_MOUSE_MOTION && e.motion.which != SDL_TOUCH_MOUSEID &&
                SDL_ConvertEventToRenderCoordinates(ren, &e)) {
                px = (float)e.motion.x;
                py = (float)e.motion.y;
                hit = 0;
            } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.which != SDL_TOUCH_MOUSEID &&
                       e.button.button == SDL_BUTTON_LEFT && SDL_ConvertEventToRenderCoordinates(ren, &e)) {
                px = (float)e.button.x;
                py = (float)e.button.y;
                hit = 0;
                press = 1;
            } else if (e.type == SDL_EVENT_FINGER_UP && event_xy(ren, &e, &px, &py)) {
                hit = 0;
                press = 1;
            }
            if (hit == 0) {
                for (int i = 0; i < 2; i++) {
                    if (px < opt[i].x || py < opt[i].y || px >= opt[i].x + opt[i].w || py >= opt[i].y + opt[i].h) continue;
                    choice = i;
                    if (press) answer = i;
                }
            }
#ifndef CLIM_SWITCH
            if (e.type == SDL_EVENT_GAMEPAD_ADDED && pad && !*pad) *pad = SDL_OpenGamepad(e.gdevice.which);
            if (e.type == SDL_EVENT_GAMEPAD_REMOVED && pad && *pad && SDL_GetGamepadID(*pad) == e.gdevice.which) {
                SDL_CloseGamepad(*pad);
                *pad = NULL;
            }
#endif
        }

        uint8_t bits = pad_bits(pad, swap_buttons);
        uint8_t edge = (uint8_t)(bits & ~prev);
        prev = bits;
        if (answer < 0) {
            if (edge & (PAD_UP | PAD_LEFT)) choice = 0;
            if (edge & (PAD_DOWN | PAD_RIGHT)) choice = 1;
            if (edge & PAD_C) answer = choice;
            else if (edge & PAD_B) answer = 0;
        }
        SDL_Delay(16);
    }

    /* Let the answer's button go before the game or the launcher reads it. */
    for (int i = 0; i < 300; i++) {
        SDL_PumpEvents();
#ifdef CLIM_SWITCH
        const Uint8 *k = SDL_GetKeyboardState(NULL);
#else
        const bool *k = SDL_GetKeyboardState(NULL);
#endif
        if (!pad_bits(pad, swap_buttons) && !k[SDL_SCANCODE_RETURN] && !k[SDL_SCANCODE_C] && !k[SDL_SCANCODE_X]) break;
        SDL_Delay(10);
    }
    return answer == 1;
}

static void launcher_behind(void *ud) {
    Draw *d = ud;
    d->no_present = 1;
    paint(d);
    d->no_present = 0;
}

#ifdef CLIM_CONVERTER
typedef struct {
    Draw *d;
    ClimMenuFacts *facts;
    ClimMenu *menu;
    ClimLauncherCfg *cfg;
    SDL_Gamepad **pad;
    int row;                  /* CLIM_ROW_MUSIC_ADD (a file) or CLIM_ROW_MUSIC_CONVERT (a folder) */
} Converting;

/* Show how far the job is. The menu takes no input until it is done. */
static void convert_progress(void *ud, int done, int total, const char *file) {
    Converting *c = ud;
    if (total)
        snprintf(c->facts->status, sizeof c->facts->status, "Converting %d of %d: %.60s", done + 1, total, file);
    else snprintf(c->facts->status, sizeof c->facts->status, "Unpacking: %.60s", file);
    clim_menu_open(c->menu, c->cfg, c->facts, CLIM_PAGE_SETTINGS, c->row);
    SDL_PumpEvents();
    paint(c->d);
}

static int convert_replace(void *ud, const char *pack) {
    Converting *c = ud;
    char line[96];
    snprintf(line, sizeof line, "\"%s\" is already installed.", pack);
    return clim_confirm(c->d->ren, c->pad, c->cfg->win.swap_buttons, launcher_behind, c->d,
                        "Replace the pack?", line, NULL, "Keep it", "Replace");
}

/* Pick a file or a folder and add the pack in it. 0 when the window was closed. */
static int add_music(Converting *c, ClimLauncherHost *host) {
    static const SDL_DialogFileFilter filters[] = {
        {"Music pack", "zip;7z;rar;wav"},
        {"All files", "*"},
    };
    dialog_path[0] = 0;
    SDL_SetAtomicInt(&dialog_state, 1);
    if (c->row == CLIM_ROW_MUSIC_ADD) SDL_ShowOpenFileDialog(on_dialog, NULL, host->win, filters, 2, NULL, false);
    else SDL_ShowOpenFolderDialog(on_dialog, NULL, host->win, NULL, false);
    int st = pump_dialog(host->ren, NULL, NULL);
    if (st < 0) return 0;
    char said[384] = "";
    if (st == 2) {
        char path[4096];
        copy_text(path, sizeof path, dialog_path);
        ClimConvertHost to = {convert_replace, convert_progress, c};
        ClimConvert r;
        int rc = clim_add_music(path, 0, &to, &r);
        if (rc == CLIM_CONVERT_OK) {
            copy_text(c->cfg->music_pack, sizeof c->cfg->music_pack, r.pack);
            c->cfg->music_on = 1;
            clim_launcher_cfg_save(c->cfg);
            snprintf(said, sizeof said, "Added \"%s\"", r.pack);
            size_t at = strlen(said);
            if (r.converted) snprintf(said + at, sizeof said - at, ": %d with loop points", r.loops);
            at = strlen(said);
            if (r.lowered) snprintf(said + at, sizeof said - at, ", %d long ones saved at 32 kHz", r.lowered);
        } else {
            copy_text(said, sizeof said, r.msg);
            if (rc == CLIM_CONVERT_FAILED) fprintf(stderr, "music: %s\n", r.msg);
        }
        /* presses made while it worked are not for the menu */
        SDL_FlushEvents(SDL_EVENT_KEY_DOWN, SDL_EVENT_FINGER_CANCELED);
    } else if (st == 4) {
        copy_text(said, sizeof said, "The file dialog failed.");
    }
    host->status[0] = 0;
    refresh_facts(c->facts, c->cfg, host);
    copy_text(c->facts->status, sizeof c->facts->status, said);
    return 1;
}
#endif

int clim_launcher_run(ClimLauncherCfg *cfg, ClimLauncherHost *host, char *save_out, size_t save_n) {
    if (!cfg || !host || !host->win || !host->ren || !save_out) return 0;
    font_init(host->ren);
    ClimMenu menu;
    ClimMenuFacts facts;
    char locked[4096];
    locked[0] = 0;
    if (host->save_locked && save_out[0]) copy_text(locked, sizeof locked, save_out);

    refresh_facts(&facts, cfg, host);
    if (locked[0]) apply_locked_save(&facts, locked);
    if (host->status[0] && !facts.status[0]) copy_text(facts.status, sizeof facts.status, host->status);

    int page = host->open_page;
    if (page != CLIM_PAGE_SETTINGS && page != CLIM_PAGE_MAIN) page = CLIM_PAGE_MAIN;
    clim_menu_open(&menu, cfg, &facts, page, page == CLIM_PAGE_MAIN ? CLIM_ROW_START : CLIM_ROW_ROM);
    host->open_page = CLIM_PAGE_MAIN;

    if (host->auto_start && facts.start_ok) {
        if (begin_start(cfg, host, &facts, save_out, save_n)) return 1;
    }

    Draw d;
    memset(&d, 0, sizeof d);
    d.ren = host->ren;
    d.win = host->win;
    d.menu = &menu;
    d.facts = &facts;
    size_rows(&d);

    uint8_t pad_prev = 0;
    int swapped = cfg->win.swap_buttons;
    Uint64 pad_rep = 0;
    int finger = 0;
    float finger_x = 0, finger_y = 0;
    int finger_drag = 0;
    int finger_scroll = 0;
    char pending_dir[CLIM_CFG_PATH];
    char old_save[4096], new_save[4096];
    pending_dir[0] = 0;

    for (;;) {
        paint(&d);
        SDL_Event e;
        int got = SDL_WaitEventTimeout(&e, 16);
        int acted = CLIM_ACT_NONE;
        int closing = 0;
        if (got) do {
            if (e.type == SDL_EVENT_QUIT) closing = 1;
#ifndef CLIM_SWITCH
            if (e.type == SDL_EVENT_WINDOW_RESIZED) {
                int w = 0, h = 0;
                if (SDL_GetWindowSize(host->win, &w, &h) && w >= 320 && w <= 7680 && h >= 224 && h <= 4320) {
                    cfg->win.width = w;
                    cfg->win.height = h;
                }
                size_rows(&d);
            }
#endif
#ifdef __ANDROID__
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_AC_BACK && !e.key.repeat) {
                acted = clim_menu_back(&menu, cfg, &facts);
            }
#endif
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                SDL_Scancode sc = CLIM_KEY_SCANCODE(e);
                if (sc == SDL_SCANCODE_ESCAPE || sc == SDL_SCANCODE_X)
                    acted = clim_menu_back(&menu, cfg, &facts);
                else if (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER || sc == SDL_SCANCODE_C)
                    acted = clim_menu_activate(&menu, cfg, &facts);
            }
            if (e.type == SDL_EVENT_KEY_DOWN &&
                (CLIM_KEY_SCANCODE(e) == SDL_SCANCODE_UP || CLIM_KEY_SCANCODE(e) == SDL_SCANCODE_DOWN ||
                 CLIM_KEY_SCANCODE(e) == SDL_SCANCODE_LEFT || CLIM_KEY_SCANCODE(e) == SDL_SCANCODE_RIGHT)) {
                if (CLIM_KEY_SCANCODE(e) == SDL_SCANCODE_UP) clim_menu_move(&menu, -1);
                else if (CLIM_KEY_SCANCODE(e) == SDL_SCANCODE_DOWN) clim_menu_move(&menu, +1);
                else acted = clim_menu_adjust(&menu, cfg, &facts, CLIM_KEY_SCANCODE(e) == SDL_SCANCODE_LEFT ? -1 : +1);
            }
#ifndef CLIM_SWITCH
            if (e.type == SDL_EVENT_DROP_FILE && e.drop.data && e.drop.data[0]) {
                if (remember_rom(cfg, host, e.drop.data)) {
                    refresh_facts(&facts, cfg, host);
                    if (locked[0]) apply_locked_save(&facts, locked);
                    clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_MAIN, CLIM_ROW_START);
                } else {
                    copy_text(facts.status, sizeof facts.status, host->status);
                    clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_SETTINGS, CLIM_ROW_ROM);
                }
            }
#endif
            if ((e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                 e.type == SDL_EVENT_MOUSE_WHEEL) && !finger) {
                /* the mouse: hover lights the row or Back, a left click is a tap, the wheel moves the focus
                 * (a touch screen's own mouse copies are skipped: its fingers are handled below) */
                SDL_MouseID who = e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.which
                                : e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? e.button.which : e.wheel.which;
                if (who != SDL_TOUCH_MOUSEID && SDL_ConvertEventToRenderCoordinates(host->ren, &e)) {
                    if (e.type == SDL_EVENT_MOUSE_WHEEL) {
                        if (e.wheel.y != 0.f) clim_menu_move(&menu, e.wheel.y > 0.f ? -1 : +1);   /* (the list follows the focus) */
                    } else {
                        float x = e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.x : e.button.x;
                        float y = e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.y : e.button.y;
                        int on_back = d.back_on && x >= d.back.x && y >= d.back.y && x < d.back.x + d.back.w &&
                                      y < d.back.y + d.back.h;
                        int row = on_back ? -1 : hit_row(&d, x, y);
                        if (e.type == SDL_EVENT_MOUSE_MOTION) {
                            d.back_hover = on_back;
                            if (row >= 0 && !menu.rows[row].info) menu.focus = row;
                        } else if (e.button.button == SDL_BUTTON_LEFT) {
                            if (on_back) acted = clim_menu_back(&menu, cfg, &facts);
                            else if (row >= 0 && !menu.rows[row].info) {
                                menu.focus = row;
                                acted = clim_menu_activate(&menu, cfg, &facts);
                            }
                        } else if (e.button.button == SDL_BUTTON_RIGHT) {
                            acted = clim_menu_back(&menu, cfg, &facts);
                        }
                    }
                }
            }
            if (e.type == SDL_EVENT_FINGER_DOWN) {
                float x, y;
                if (event_xy(host->ren, &e, &x, &y)) {
                    finger = 1;
                    finger_drag = 0;
                    finger_x = x;
                    finger_y = y;
                    finger_scroll = d.scroll;
                }
            } else if (e.type == SDL_EVENT_FINGER_MOTION && finger) {
                float x, y;
                if (event_xy(host->ren, &e, &x, &y) && (y - finger_y > 12.f || finger_y - y > 12.f)) {
                    finger_drag = 1;
                    int delta = (int)((y - finger_y) / (float)d.row_h);
                    d.scroll = finger_scroll - delta;
                }
            } else if ((e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED) && finger) {
                float x, y;
                finger = 0;
                if (!finger_drag && event_xy(host->ren, &e, &x, &y)) {
                    if (d.back_on && x >= d.back.x && y >= d.back.y && x < d.back.x + d.back.w && y < d.back.y + d.back.h)
                        acted = clim_menu_back(&menu, cfg, &facts);
                    else {
                        int row = hit_row(&d, x, y);
                        if (row >= 0 && !menu.rows[row].info) {
                            menu.focus = row;
                            acted = clim_menu_activate(&menu, cfg, &facts);
                        }
                    }
                }
            }
#ifndef CLIM_SWITCH
            if (e.type == SDL_EVENT_GAMEPAD_ADDED && host->pad && !*host->pad)
                *host->pad = SDL_OpenGamepad(e.gdevice.which);
            if (e.type == SDL_EVENT_GAMEPAD_REMOVED && host->pad && *host->pad &&
                SDL_GetGamepadID(*host->pad) == e.gdevice.which) {
                SDL_CloseGamepad(*host->pad);
                *host->pad = NULL;
            }
#endif
        } while (acted == CLIM_ACT_NONE && SDL_PollEvent(&e));

        ClimPad in = {0};
        int have_pad = 0;
#ifdef CLIM_SWITCH
        have_pad = clim_switch_pad(&in);
#else
        if (host->pad && *host->pad) {
            SDL_Gamepad *pad = *host->pad;
            have_pad = 1;
            in.west = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_WEST);
            in.south = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH);
            in.east = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_EAST);
            in.north = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_NORTH);
            in.up = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP);
            in.down = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
            in.left = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
            in.right = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
            in.axis_x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
            in.axis_y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
    if (cfg->win.swap_buttons) clim_pad_swap(&in);
        }
#endif
        /* Changing the layout renames the button still held down: wait for it to be let go. */
        if (cfg->win.swap_buttons != swapped) {
            swapped = cfg->win.swap_buttons;
            pad_prev = 0xFF;
            have_pad = 0;
        }
        if (have_pad) {
            uint8_t bits = clim_map_pad(&in);
            uint8_t edge = (uint8_t)(bits & ~pad_prev);
            uint8_t dirs = (uint8_t)(bits & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT));
            Uint64 now = SDL_GetTicks();
            if (acted == CLIM_ACT_NONE && (edge & PAD_C))
                acted = clim_menu_activate(&menu, cfg, &facts);
            else if (acted == CLIM_ACT_NONE && (edge & PAD_B))
                acted = clim_menu_back(&menu, cfg, &facts);
            else if (dirs && (edge & dirs || (pad_rep && now - pad_rep >= 200))) {
                if (dirs & PAD_UP) clim_menu_move(&menu, -1);
                else if (dirs & PAD_DOWN) clim_menu_move(&menu, +1);
                else if (dirs & PAD_LEFT) acted = clim_menu_adjust(&menu, cfg, &facts, -1);
                else if (dirs & PAD_RIGHT) acted = clim_menu_adjust(&menu, cfg, &facts, +1);
                pad_rep = now;
            }
            if (!dirs) pad_rep = 0;
            pad_prev = bits;
        }

        if (closing || (acted == CLIM_ACT_BACK && !host->android)) {
            if (clim_confirm(host->ren, host->pad, cfg->win.swap_buttons, launcher_behind, &d,
                             "Quit Climatrol?", NULL, NULL, "Stay", "Quit")) {
                clim_launcher_cfg_save(cfg);
                return 0;
            }
            pad_prev = 0xFF;
            finger = 0;
            continue;
        }

        if (acted == CLIM_ACT_APPLY) {
            clim_wide_set(cfg->widescreen);
            clim_battler_set(cfg->battle_detail);
            clim_touch_set_opacity(cfg->win.touch_opacity / 100.f);
#if !defined(__ANDROID__) && !defined(CLIM_SWITCH)
            SDL_SetWindowFullscreen(host->win, cfg->win.fullscreen);
#endif
            clim_launcher_cfg_save(cfg);
        } else if (acted == CLIM_ACT_QUIT) {
            clim_launcher_cfg_save(cfg);
            return 0;
        } else if (acted == CLIM_ACT_BACK && host->android) {
            clim_launcher_cfg_save(cfg);
#ifdef __ANDROID__
            clim_android_move_to_back();
#endif
        } else if (acted == CLIM_ACT_START) {
            if (begin_start(cfg, host, &facts, save_out, save_n)) {
                if (locked[0]) copy_text(save_out, save_n, locked);
                clim_launcher_cfg_save(cfg);
                return 1;
            }
            copy_text(facts.status, sizeof facts.status, host->status);
            clim_menu_open(&menu, cfg, &facts, menu.page, CLIM_ROW_START);
        } else if (acted == CLIM_ACT_PICK_ROM) {
#ifdef CLIM_SWITCH
            char list[ROM_MAX + 1][256];
            int n = rom_candidates(list);
            if (n == 0) {
                copy_text(host->status, sizeof host->status,
                          "No ROM found. Put the Rev A ROM at switch/climatrol/climatrol.bin, or in switch/climatrol/roms/.");
            } else {
                char cur[4096];
                int at = -1;
                cur[0] = 0;
                current_rom(cfg, host, cur, sizeof cur);
                for (int i = 0; i < n; i++)
                    if (!strcmp(list[i], cur)) at = i;
                remember_rom(cfg, host, list[(at + 1) % n]);
            }
            refresh_facts(&facts, cfg, host);
            if (host->status[0]) copy_text(facts.status, sizeof facts.status, host->status);
            clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_SETTINGS, CLIM_ROW_ROM);
#else
            dialog_path[0] = 0;
            SDL_SetAtomicInt(&dialog_state, 1);
            SDL_ShowOpenFileDialog(on_dialog, NULL, host->win, rom_filters, 2, NULL, false);
            int st = pump_dialog(host->ren, NULL, NULL);
            if (st < 0) return 0;
            if (st == 2) {
#ifdef __ANDROID__
                take_android_rom(cfg, host, dialog_path);
#else
                remember_rom(cfg, host, dialog_path);
#endif
                refresh_facts(&facts, cfg, host);
                if (locked[0]) apply_locked_save(&facts, locked);
                if (host->status[0]) copy_text(facts.status, sizeof facts.status, host->status);
                clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_SETTINGS, CLIM_ROW_ROM);
            }
#endif
#ifndef CLIM_SWITCH
        } else if (acted == CLIM_ACT_PICK_DIR) {
            dialog_path[0] = 0;
            SDL_SetAtomicInt(&dialog_state, 1);
            SDL_ShowOpenFolderDialog(on_dialog, NULL, host->win, cfg->save_dir[0] ? cfg->save_dir : NULL, false);
            int st = pump_dialog(host->ren, NULL, NULL);
            if (st < 0) return 0;
            if (st == 2 && strlen(dialog_path) < sizeof pending_dir) {
                char rom[4096];
                rom[0] = 0;
                current_rom(cfg, host, rom, sizeof rom);
                int offered = 0;
                if (!clim_resolve_save_path_in(NULL, rom[0] ? rom : NULL, dialog_path, new_save, sizeof new_save)) {
                    copy_text(host->status, sizeof host->status, "Could not use that folder.");
                } else if (clim_resolve_save_path_in(NULL, rom[0] ? rom : NULL,
                                                     cfg->save_dir[0] ? cfg->save_dir : NULL,
                                                     old_save, sizeof old_save) &&
                           !clim_save_file_ok(new_save) && clim_save_file_ok(old_save)) {
                    copy_text(pending_dir, sizeof pending_dir, dialog_path);
                    snprintf(facts.copy_note, sizeof facts.copy_note,
                             "Copy the save into the new folder? The game will use %s. The old file stays at %s.",
                             new_save, old_save);
                    offered = 1;
                } else {
                    accept_dir(cfg, dialog_path);
                    host->status[0] = 0;
                }
                if (offered) {
                    clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_COPY, CLIM_ROW_YES);
                } else {
                    refresh_facts(&facts, cfg, host);
                    if (locked[0]) apply_locked_save(&facts, locked);
                    if (host->status[0]) copy_text(facts.status, sizeof facts.status, host->status);
                    clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_SETTINGS, CLIM_ROW_SAVE);
                }
            } else if (st == 4) {
                copy_text(host->status, sizeof host->status, "The folder dialog failed.");
                copy_text(facts.status, sizeof facts.status, host->status);
                clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_SETTINGS, CLIM_ROW_SAVE);
            }
#endif
        } else if (acted == CLIM_ACT_COPY_YES || acted == CLIM_ACT_COPY_NO) {
            if (acted == CLIM_ACT_COPY_YES && pending_dir[0]) {
                if (!clim_copy_save_file(old_save, new_save))
                    copy_text(host->status, sizeof host->status, "The save could not be copied. The new folder is still the one that will be used.");
            }
            if (pending_dir[0]) accept_dir(cfg, pending_dir);
            pending_dir[0] = 0;
            refresh_facts(&facts, cfg, host);
            if (locked[0]) apply_locked_save(&facts, locked);
            if (host->status[0]) copy_text(facts.status, sizeof facts.status, host->status);
            clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_SETTINGS, CLIM_ROW_SAVE);
#ifdef __ANDROID__
        } else if (acted == CLIM_ACT_PICK_MUSIC) {
            dialog_path[0] = 0;
            SDL_SetAtomicInt(&dialog_state, 1);
            SDL_ShowOpenFileDialog(on_dialog, NULL, host->win, music_filters, 2, NULL, false);
            int st = pump_dialog(host->ren, NULL, NULL);
            if (st < 0) return 0;
            if (st == 2) {
                char local[4096];
                int drop = 0;
                int copied = 0;
                local[0] = 0;
                char root[4096];
                if (clim_data_dir(root, sizeof root) &&
                    snprintf(local, sizeof local, "%s/import.tmp", root) < (int)sizeof local &&
                    clim_android_copy_uri(dialog_path, local)) {
                    drop = 1;
                    copied = 1;
                } else {
                    if (local[0]) remove(local);
                    copy_text(host->status, sizeof host->status, "That file could not be copied.");
                }
                if (copied) {
                    char id[CLIM_MOD_NAME];
                    char err[192];
                    id[0] = 0;
                    err[0] = 0;
                    int ok = clim_mods_install_music(local, id, sizeof id, err, sizeof err);
                    if (drop) remove(local);
                    if (!ok)
                        copy_text(host->status, sizeof host->status,
                                  err[0] ? err : "That file could not be installed.");
                    else {
                        copy_text(cfg->music_pack, sizeof cfg->music_pack, id);
                        cfg->music_on = 1;
                        copy_text(host->status, sizeof host->status,
                                  "Installed. Name song files by id, such as 81.wav. CLIM_MUSIC_LOG=1 prints each song.");
                        clim_launcher_cfg_save(cfg);
                    }
                }
            } else if (st == 4) {
                copy_text(host->status, sizeof host->status, "The file dialog failed.");
            }
            refresh_facts(&facts, cfg, host);
            if (locked[0]) apply_locked_save(&facts, locked);
            if (host->status[0]) copy_text(facts.status, sizeof facts.status, host->status);
            clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_SETTINGS, CLIM_ROW_MUSIC_ADD);
#endif
#ifdef CLIM_CONVERTER
        } else if (acted == CLIM_ACT_PICK_MUSIC || acted == CLIM_ACT_CONVERT_MUSIC) {
            Converting c = {&d, &facts, &menu, cfg, host->pad,
                            acted == CLIM_ACT_PICK_MUSIC ? CLIM_ROW_MUSIC_ADD : CLIM_ROW_MUSIC_CONVERT};
            if (!add_music(&c, host)) return 0;
            if (locked[0]) apply_locked_save(&facts, locked);
            clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_SETTINGS, c.row);
            pad_prev = 0xFF;
            finger = 0;
#endif
        } else if (acted == CLIM_ACT_EXPORT) {
#ifdef __ANDROID__
            char save[4096];
            char rom[4096];
            rom[0] = 0;
            current_rom(cfg, host, rom, sizeof rom);
            if (clim_resolve_save_path_in(locked[0] ? locked : NULL, rom, NULL, save, sizeof save) &&
                clim_save_file_ok(save)) {
                dialog_path[0] = 0;
                SDL_SetAtomicInt(&dialog_state, 1);
                static const SDL_DialogFileFilter filt[] = {{"Save", "sram"}, {"All files", "*"}};
                SDL_ShowSaveFileDialog(on_dialog, NULL, host->win, filt, 2, CLIM_SAVE_NAME);
                int st = pump_dialog(host->ren, NULL, NULL);
                if (st < 0) return 0;
                if (st == 2 && !clim_android_export_file(save, dialog_path))
                    copy_text(host->status, sizeof host->status, "The save could not be copied.");
                else if (st == 2)
                    host->status[0] = 0;
            }
            if (host->status[0]) copy_text(facts.status, sizeof facts.status, host->status);
            clim_menu_open(&menu, cfg, &facts, CLIM_PAGE_SETTINGS, CLIM_ROW_EXPORT);
#else
            (void)0;
#endif
        }
    }
}
