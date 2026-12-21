/* Launcher window: one list of rows for the keyboard, a pad, and touch.
 * The choices themselves live in menu.c, which does not know about SDL. */
#include "launcher.h"

#include "bus.h"
#include "padmap.h"
#include "platform_android.h"
#include "run.h"
#include "touch.h"
#include "userdir.h"
#include "wide.h"
#include "modern.h"

#ifndef PSII_SWITCH
#include <SDL3/SDL_dialog.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wcast-qual"
#endif
#include "stb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

static SDL_Texture *font_tex;
static stbtt_bakedchar font_ch[96];
static int font_ok;
static const float FONT_PX = 32.f;

static void copy_text(char *dst, size_t n, const char *s) {
    if (!s) s = "";
    snprintf(dst, n, "%s", s);
}

#if !defined(__ANDROID__) && !defined(PSII_SWITCH)
static void *file_bytes(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long len = ftell(f);
    if (len <= 0 || len > 8 * 1024 * 1024) { fclose(f); return NULL; }
    rewind(f);
    void *b = malloc((size_t)len);
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) { fclose(f); free(b); return NULL; }
    fclose(f);
    *n = (size_t)len;
    return b;
}
#endif

static void *load_font_file(size_t *n) {
#ifdef __ANDROID__
    return SDL_LoadFile("NotoSans-Regular.ttf", n);
#elif defined(PSII_SWITCH)
    return psii_switch_font_copy(n);
#else
    const char *rel[] = {
        "res/fonts/NotoSans-Regular.ttf",
        "../../res/fonts/NotoSans-Regular.ttf",
        "../share/psii-recomp/NotoSans-Regular.ttf",
        "NotoSans-Regular.ttf",
    };
    char base_path[1024];
    const char *base = SDL_GetBasePath();
    for (int i = 0; i < 4; i++) {
        if (base && snprintf(base_path, sizeof base_path, "%s%s", base, rel[i]) < (int)sizeof base_path) {
            void *b = file_bytes(base_path, n);
            if (b) return b;
        }
        void *b = file_bytes(rel[i], n);
        if (b) return b;
    }
    return NULL;
#endif
}

static void font_init(SDL_Renderer *ren) {
    if (font_ok || !ren) return;
    size_t n = 0;
    unsigned char *ttf = load_font_file(&n);
    if (!ttf) return;
    const int dim = 512;
    unsigned char *alpha = calloc((size_t)dim * (size_t)dim, 1);
    if (!alpha) {
#ifdef __ANDROID__
        SDL_free(ttf);
#else
        free(ttf);
#endif
        return;
    }
    int rows = stbtt_BakeFontBitmap(ttf, 0, FONT_PX, alpha, dim, dim, 32, 96, font_ch);
#ifdef __ANDROID__
    SDL_free(ttf);
#else
    free(ttf);
#endif
    if (rows <= 0) { free(alpha); return; }
    SDL_Surface *surf = SDL_CreateSurface(dim, dim, SDL_PIXELFORMAT_RGBA32);
    if (!surf) { free(alpha); return; }
    if (!SDL_LockSurface(surf)) { SDL_DestroySurface(surf); free(alpha); return; }
    Uint32 *out = (Uint32 *)surf->pixels;
    int pitch = surf->pitch / 4;
    for (int y = 0; y < dim; y++) {
        for (int x = 0; x < dim; x++) {
            unsigned char a = alpha[y * dim + x];
            out[y * pitch + x] = (Uint32)a << 24 | 0x00FFFFFFu;
        }
    }
    SDL_UnlockSurface(surf);
    free(alpha);
    font_tex = SDL_CreateTextureFromSurface(ren, surf);
    SDL_DestroySurface(surf);
    if (!font_tex) return;
    SDL_SetTextureBlendMode(font_tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(font_tex, SDL_SCALEMODE_LINEAR);
    font_ok = 1;
}

static float text_width(const char *s, float scale) {
    if (!s) return 0;
    if (!font_ok) return (float)strlen(s) * 8.f * scale;
    float w = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        int c = (*p < 32 || *p > 126) ? '?' : (int)*p;
        w += font_ch[c - 32].xadvance * scale;
    }
    return w;
}

static void draw_text(SDL_Renderer *ren, float x, float y, float scale, const char *s, int r, int g, int b) {
    if (!s || !s[0]) return;
    if (!font_ok) {
        SDL_SetRenderScale(ren, scale, scale);
        SDL_SetRenderDrawColor(ren, (Uint8)r, (Uint8)g, (Uint8)b, 255);
        SDL_RenderDebugText(ren, x / scale, y / scale, s);
        SDL_SetRenderScale(ren, 1.f, 1.f);
        return;
    }
    SDL_SetTextureColorMod(font_tex, (Uint8)r, (Uint8)g, (Uint8)b);
    float pen = x;
    float base = y + FONT_PX * scale * 0.8f;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        int c = (*p < 32 || *p > 126) ? '?' : (int)*p;
        const stbtt_bakedchar *ch = &font_ch[c - 32];
        SDL_FRect src = {(float)ch->x0, (float)ch->y0, (float)(ch->x1 - ch->x0), (float)(ch->y1 - ch->y0)};
        SDL_FRect dst = {pen + ch->xoff * scale, base + ch->yoff * scale, src.w * scale, src.h * scale};
        SDL_RenderTexture(ren, font_tex, &src, &dst);
        pen += ch->xadvance * scale;
    }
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

static int current_rom(const PsiiLauncherCfg *cfg, const PsiiLauncherHost *host, char *out, size_t n) {
#ifdef __ANDROID__
    (void)cfg;
    (void)host;
    return psii_resolve_rom_path(NULL, NULL, out, n);
#else
    if (host->session_rom && host->session_rom[0]) {
        int wrote = snprintf(out, n, "%s", host->session_rom);
        return wrote > 0 && (size_t)wrote < n;
    }
    return psii_resolve_rom_path(NULL, cfg->rom_path, out, n);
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

static void refresh_facts(PsiiMenuFacts *f, PsiiLauncherCfg *cfg, PsiiLauncherHost *host) {
    memset(f, 0, sizeof *f);
    f->android = host->android;
    f->show_opacity = host->show_opacity;
    f->show_fullscreen = host->show_fullscreen;
    f->save_locked = host->save_locked;
#ifdef PSII_SWITCH
    f->no_dialogs = 1;
#endif
#ifdef PSII_VERSION
    copy_text(f->version, sizeof f->version, PSII_VERSION);
#else
    copy_text(f->version, sizeof f->version, "dev");
#endif
    char dir[1024];
    if (psii_config_dir(dir, sizeof dir))
        snprintf(f->config_path, sizeof f->config_path, "%s/config.ini", dir);
    else
        copy_text(f->config_path, sizeof f->config_path, "(unknown)");

    char rom[4096];
    rom[0] = 0;
    if (!current_rom(cfg, host, rom, sizeof rom)) {
        copy_text(f->rom_shown, sizeof f->rom_shown, "(none)");
        copy_text(f->start_why, sizeof f->start_why, "Choose a ROM in Settings, then Game.");
    } else {
        show_tail(f->rom_shown, sizeof f->rom_shown, rom);
        char why[192];
        f->start_ok = psii_rom_check(rom, why, sizeof why);
        if (!f->start_ok) copy_text(f->start_why, sizeof f->start_why, why);
    }
    char save[4096];
    save[0] = 0;
    if (!psii_choose_save(NULL, rom[0] ? rom : NULL, host->android ? NULL : cfg->save_dir,
                          cfg->xlat_on, cfg->xlat_patch, save, sizeof save))
        save[0] = 0;
    show_tail(f->save_shown, sizeof f->save_shown, save);
    f->save_exists = psii_save_file_ok(save);
    psii_slots_describe(save[0] ? save : NULL, f->slot);
    f->nmusic = psii_mods_list(0, f->music_name, PSII_MENU_PACKS);
    f->nxlat = psii_mods_list(1, f->xlat_name, PSII_MENU_PACKS);
    if (host->status[0]) copy_text(f->status, sizeof f->status, host->status);
}

/* The command-line save path replaces the folder for this run. */
static void apply_locked_save(PsiiMenuFacts *f, const char *locked) {
    if (!locked || !locked[0]) return;
    show_tail(f->save_shown, sizeof f->save_shown, locked);
    f->save_exists = psii_save_file_ok(locked);
    f->save_locked = 1;
    psii_slots_describe(locked, f->slot);
}

#ifndef PSII_SWITCH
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

static const SDL_DialogFileFilter music_filters[] = {
    {"Music pack", "zip;wav"},
    {"All files", "*"},
};

static const SDL_DialogFileFilter xlat_filters[] = {
    {"Translation", "ips;bps"},
    {"All files", "*"},
};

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
/* No dialogs on a console. Game > ROM steps through the cartridge images on the SD card instead. */
#define ROM_DIR "/switch/psii/roms"
#define ROM_MAX 24
static int rom_candidates(char list[][256]) {
    int n = 0;
    char dflt[256];
    if (psii_resolve_rom_path(NULL, NULL, dflt, sizeof dflt) && psii_rom_check(dflt, NULL, 0))
        snprintf(list[n++], 256, "%s", dflt);
    DIR *d = opendir(ROM_DIR);
    struct dirent *ent;
    while (d && (ent = readdir(d)) && n < ROM_MAX) {
        size_t len = strlen(ent->d_name);
        if (len < 4 || (strcmp(ent->d_name + len - 4, ".bin") && strcmp(ent->d_name + len - 3, ".md"))) continue;
        char path[256];
        if (snprintf(path, sizeof path, "%s/%s", ROM_DIR, ent->d_name) >= (int)sizeof path) continue;
        if (psii_rom_check(path, NULL, 0)) snprintf(list[n++], 256, "%s", path);
    }
    if (d) closedir(d);
    return n;
}
#endif

static int begin_start(PsiiLauncherCfg *cfg, PsiiLauncherHost *host, const PsiiMenuFacts *f,
                       char *save_out, size_t save_n) {
    char rom[4096];
    if (!f->start_ok || !current_rom(cfg, host, rom, sizeof rom)) return 0;
    const char *explicit = NULL;
    if (host->save_locked && save_out && save_out[0]) explicit = save_out;
    char save[4096];
    char err[192];
    err[0] = 0;
    if (!psii_boot_prepare(rom, explicit, host->android ? NULL : cfg->save_dir,
                           cfg->music_on, cfg->music_pack, cfg->xlat_on, cfg->xlat_patch,
                           save, sizeof save, err, sizeof err)) {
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
    PsiiMenu *menu;
    PsiiMenuFacts *facts;
    float scale;
    int scroll;
    SDL_FRect rows[PSII_MENU_ROWS];
    SDL_FRect back;
    int back_on;
    int back_hover;                   /* the mouse is over Back */
    SDL_Rect area;
    int row_h;
} Draw;

static void draw_note(Draw *d, float x, float y, float max_w, float scale) {
    const char *s = d->menu->note;
    if (!s[0]) return;
    char line[128];
    int n = 0;
    float ly = y;
    for (int lines = 0; lines < 3 && *s; lines++) {
        n = 0;
        while (*s && n < (int)sizeof line - 1) {
            line[n] = *s;
            line[n + 1] = 0;
            if (text_width(line, scale) > max_w) { line[n] = 0; break; }
            n++;
            s++;
        }
        if (n == 0 && *s) { line[0] = *s++; line[1] = 0; }
        while (*s == ' ') s++;
        draw_text(d->ren, x, ly, scale, line, 232, 226, 208);
        ly += FONT_PX * scale;
    }
}

static void paint(Draw *d) {
    SDL_Renderer *ren = d->ren;
    int ow = 0, oh = 0;
    if (!SDL_GetRenderOutputSize(ren, &ow, &oh) || ow < 1 || oh < 1) return;
    SDL_SetRenderLogicalPresentation(ren, ow, oh, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetRenderScale(ren, 1.f, 1.f);
    SDL_SetRenderDrawColor(ren, 16, 24, 48, 255);
    SDL_RenderClear(ren);
    d->area = content_rect(d->win, ren);
    int back_h = d->menu->page == PSII_PAGE_MAIN ? 0 : d->row_h;
    int title_h = d->row_h;
    int note_h = d->menu->note[0] ? (int)(FONT_PX * d->scale * 3.f) : 0;
    SDL_Rect list = d->area;
    list.y += title_h;
    list.h -= title_h + note_h + back_h;
    if (list.h < d->row_h) list.h = d->row_h;
    int visible = list.h / d->row_h;
    if (visible < 1) visible = 1;
    int focus = d->menu->focus;
    if (focus >= 0) {
        if (focus < d->scroll) d->scroll = focus;
        if (focus >= d->scroll + visible) d->scroll = focus - visible + 1;
    }
    if (d->scroll < 0) d->scroll = 0;
    if (d->scroll > d->menu->nrows - visible) d->scroll = d->menu->nrows - visible;
    if (d->scroll < 0) d->scroll = 0;

    draw_text(ren, (float)d->area.x, (float)d->area.y + 4.f, d->scale, d->menu->title, 212, 175, 55);
    for (int i = 0; i < PSII_MENU_ROWS; i++) d->rows[i] = (SDL_FRect){0, 0, 0, 0};
    for (int i = d->scroll; i < d->menu->nrows && i < d->scroll + visible; i++) {
        PsiiMenuRow *r = &d->menu->rows[i];
        float y = (float)(list.y + (i - d->scroll) * d->row_h);
        SDL_FRect box = {(float)d->area.x, y, (float)d->area.w, (float)d->row_h - 6.f};
        d->rows[i] = box;
        int on = i == focus;
        if (on) {
            SDL_SetRenderDrawColor(ren, 28, 40, 72, 255);
            SDL_RenderFillRect(ren, &box);
            SDL_FRect bar = {box.x, box.y, 6.f, box.h};
            SDL_SetRenderDrawColor(ren, 212, 175, 55, 255);
            SDL_RenderFillRect(ren, &bar);
        }
        int cr = r->green ? 88 : r->enabled ? 232 : 140;
        int cg = r->green ? 196 : r->enabled ? 226 : 136;
        int cb = r->green ? 120 : r->enabled ? 208 : 120;
        float tx = box.x + 18.f;
        float ty = box.y + (box.h - FONT_PX * d->scale) * 0.5f;
        if (ty < box.y) ty = box.y;
        draw_text(ren, tx, ty, d->scale, r->label, cr, cg, cb);
        if (r->value[0]) {
            float vw = text_width(r->value, d->scale);
            float vx = box.x + box.w - vw - 12.f;
            if (vx < tx + text_width(r->label, d->scale) + 16.f)
                vx = tx + text_width(r->label, d->scale) + 16.f;
            int vr = r->green ? 88 : 212;
            int vg = r->green ? 196 : 175;
            int vb = r->green ? 120 : 55;
            draw_text(ren, vx, ty, d->scale, r->value, vr, vg, vb);
        }
    }
    if (note_h) draw_note(d, (float)d->area.x, (float)(d->area.y + d->area.h - note_h - back_h), (float)d->area.w, d->scale * 0.85f);
    d->back_on = back_h > 0;
    if (d->back_on) {
        d->back = (SDL_FRect){(float)d->area.x, (float)(d->area.y + d->area.h - back_h + 4), 160.f, (float)back_h - 8.f};
        if (d->back_hover) SDL_SetRenderDrawColor(ren, 64, 88, 150, 255);
        else SDL_SetRenderDrawColor(ren, 28, 40, 72, 255);
        SDL_RenderFillRect(ren, &d->back);
#if defined(__ANDROID__)
        draw_text(ren, d->back.x + 16.f, d->back.y + 4.f, d->scale, "Back", 232, 226, 208);
#elif defined(PSII_SWITCH)
        draw_text(ren, d->back.x + 16.f, d->back.y + 4.f, d->scale, "Back (B)", 232, 226, 208);
#else
        draw_text(ren, d->back.x + 16.f, d->back.y + 4.f, d->scale, "Back (Esc)", 232, 226, 208);
#endif
    }
    SDL_RenderPresent(ren);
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

static void accept_dir(PsiiLauncherCfg *cfg, const char *dir) {
    if (!dir || strlen(dir) >= sizeof cfg->save_dir) return;
    copy_text(cfg->save_dir, sizeof cfg->save_dir, dir);
    psii_launcher_cfg_save(cfg);
}

static int remember_rom(PsiiLauncherCfg *cfg, PsiiLauncherHost *host, const char *path) {
    char why[192];
    if (!psii_rom_check(path, why, sizeof why)) {
        copy_text(host->status, sizeof host->status, why);
        return 0;
    }
    if (strlen(path) >= host->session_rom_n || strlen(path) >= sizeof cfg->rom_path) {
        copy_text(host->status, sizeof host->status, "That path is too long.");
        return 0;
    }
#ifndef __ANDROID__
    copy_text(cfg->rom_path, sizeof cfg->rom_path, path);
    psii_launcher_cfg_save(cfg);
#endif
    copy_text(host->session_rom, host->session_rom_n, path);
    host->status[0] = 0;
    return 1;
}

#ifdef __ANDROID__
static int take_android_rom(PsiiLauncherCfg *cfg, PsiiLauncherHost *host, const char *uri) {
    char dest[4096], tmp[4096], why[192];
    why[0] = 0;
    if (!psii_resolve_rom_path(NULL, NULL, dest, sizeof dest)) return 0;
    snprintf(tmp, sizeof tmp, "%s.tmp", dest);
    if (!psii_android_copy_uri(uri, tmp)) {
        copy_text(host->status, sizeof host->status, "That file could not be copied.");
        remove(tmp);
        return 0;
    }
    if (!psii_rom_check(tmp, why, sizeof why)) {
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

int psii_launcher_run(PsiiLauncherCfg *cfg, PsiiLauncherHost *host, char *save_out, size_t save_n) {
    if (!cfg || !host || !host->win || !host->ren || !save_out) return 0;
    font_init(host->ren);
    PsiiMenu menu;
    PsiiMenuFacts facts;
    char locked[4096];
    locked[0] = 0;
    if (host->save_locked && save_out[0]) copy_text(locked, sizeof locked, save_out);

    refresh_facts(&facts, cfg, host);
    if (locked[0]) apply_locked_save(&facts, locked);
    if (host->status[0] && !facts.status[0]) copy_text(facts.status, sizeof facts.status, host->status);

    int page = host->open_page;
    if (page != PSII_PAGE_GAME && page != PSII_PAGE_MAIN) page = PSII_PAGE_MAIN;
    psii_menu_open(&menu, cfg, &facts, page, page == PSII_PAGE_MAIN ? PSII_ROW_START : PSII_ROW_ROM);
    host->open_page = PSII_PAGE_MAIN;

    if (host->auto_start && facts.start_ok) {
        if (begin_start(cfg, host, &facts, save_out, save_n)) return 1;
    }

    Draw d;
    memset(&d, 0, sizeof d);
    d.ren = host->ren;
    d.win = host->win;
    d.menu = &menu;
    d.facts = &facts;
    int ow = 0, oh = 0;
    SDL_GetRenderOutputSize(host->ren, &ow, &oh);
    d.row_h = oh / 9;
    if (d.row_h < 48) d.row_h = 48;
    if (d.row_h > 72) d.row_h = 72;
    d.scale = (float)d.row_h / 64.f;
    if (d.scale < 0.55f) d.scale = 0.55f;
    if (d.scale > 1.1f) d.scale = 1.1f;

    uint8_t pad_prev = 0;
    Uint64 pad_rep = 0;
    int finger = 0;
    float finger_x = 0, finger_y = 0;
    int finger_drag = 0;
    int finger_scroll = 0;
    char pending_dir[PSII_CFG_PATH];
    char old_save[4096], new_save[4096];
    pending_dir[0] = 0;

    for (;;) {
        paint(&d);
        SDL_Event e;
        int got = SDL_WaitEventTimeout(&e, 16);
        int acted = PSII_ACT_NONE;
        if (got) do {
            if (e.type == SDL_EVENT_QUIT) return 0;
#ifndef PSII_SWITCH
            if (e.type == SDL_EVENT_WINDOW_RESIZED) {
                int w = 0, h = 0;
                if (SDL_GetWindowSize(host->win, &w, &h) && w >= 320 && w <= 7680 && h >= 224 && h <= 4320) {
                    cfg->win.width = w;
                    cfg->win.height = h;
                }
                SDL_GetRenderOutputSize(host->ren, &ow, &oh);
                d.row_h = oh / 9;
                if (d.row_h < 48) d.row_h = 48;
                if (d.row_h > 72) d.row_h = 72;
                d.scale = (float)d.row_h / 64.f;
                if (d.scale < 0.55f) d.scale = 0.55f;
                if (d.scale > 1.1f) d.scale = 1.1f;
            }
#endif
#ifdef __ANDROID__
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_AC_BACK && !e.key.repeat) {
                acted = psii_menu_back(&menu, cfg, &facts);
            }
#endif
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                SDL_Scancode sc = PSII_KEY_SCANCODE(e);
                if (sc == SDL_SCANCODE_ESCAPE || sc == SDL_SCANCODE_X)
                    acted = psii_menu_back(&menu, cfg, &facts);
                else if (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER || sc == SDL_SCANCODE_C)
                    acted = psii_menu_activate(&menu, cfg, &facts);
            }
            if (e.type == SDL_EVENT_KEY_DOWN &&
                (PSII_KEY_SCANCODE(e) == SDL_SCANCODE_UP || PSII_KEY_SCANCODE(e) == SDL_SCANCODE_DOWN ||
                 PSII_KEY_SCANCODE(e) == SDL_SCANCODE_LEFT || PSII_KEY_SCANCODE(e) == SDL_SCANCODE_RIGHT)) {
                if (PSII_KEY_SCANCODE(e) == SDL_SCANCODE_UP) psii_menu_move(&menu, -1);
                else if (PSII_KEY_SCANCODE(e) == SDL_SCANCODE_DOWN) psii_menu_move(&menu, +1);
                else acted = psii_menu_adjust(&menu, cfg, &facts, PSII_KEY_SCANCODE(e) == SDL_SCANCODE_LEFT ? -1 : +1);
            }
#ifndef PSII_SWITCH
            if (e.type == SDL_EVENT_DROP_FILE && e.drop.data && e.drop.data[0]) {
                if (remember_rom(cfg, host, e.drop.data)) {
                    refresh_facts(&facts, cfg, host);
                    if (locked[0]) apply_locked_save(&facts, locked);
                    psii_menu_open(&menu, cfg, &facts, PSII_PAGE_MAIN, PSII_ROW_START);
                } else {
                    copy_text(facts.status, sizeof facts.status, host->status);
                    psii_menu_open(&menu, cfg, &facts, PSII_PAGE_GAME, PSII_ROW_ROM);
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
                        if (e.wheel.y != 0.f) psii_menu_move(&menu, e.wheel.y > 0.f ? -1 : +1);   /* (the list follows the focus) */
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
                            if (on_back) acted = psii_menu_back(&menu, cfg, &facts);
                            else if (row >= 0 && !menu.rows[row].info) {
                                menu.focus = row;
                                acted = psii_menu_activate(&menu, cfg, &facts);
                            }
                        } else if (e.button.button == SDL_BUTTON_RIGHT) {
                            acted = psii_menu_back(&menu, cfg, &facts);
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
                        acted = psii_menu_back(&menu, cfg, &facts);
                    else {
                        int row = hit_row(&d, x, y);
                        if (row >= 0 && !menu.rows[row].info) {
                            menu.focus = row;
                            acted = psii_menu_activate(&menu, cfg, &facts);
                        }
                    }
                }
            }
#ifndef PSII_SWITCH
            if (e.type == SDL_EVENT_GAMEPAD_ADDED && host->pad && !*host->pad)
                *host->pad = SDL_OpenGamepad(e.gdevice.which);
            if (e.type == SDL_EVENT_GAMEPAD_REMOVED && host->pad && *host->pad &&
                SDL_GetGamepadID(*host->pad) == e.gdevice.which) {
                SDL_CloseGamepad(*host->pad);
                *host->pad = NULL;
            }
#endif
        } while (acted == PSII_ACT_NONE && SDL_PollEvent(&e));

        PsiiPad in = {0};
        int have_pad = 0;
#ifdef PSII_SWITCH
        have_pad = psii_switch_pad(&in);
#else
        if (host->pad && *host->pad) {
            SDL_Gamepad *pad = *host->pad;
            have_pad = 1;
            in.west = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_WEST);
            in.south = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH);
            in.east = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_EAST);
            in.up = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP);
            in.down = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
            in.left = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
            in.right = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
            in.axis_x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
            in.axis_y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
        }
#endif
        if (have_pad) {
            uint8_t bits = psii_map_pad(&in);
            uint8_t edge = (uint8_t)(bits & ~pad_prev);
            uint8_t dirs = (uint8_t)(bits & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT));
            Uint64 now = SDL_GetTicks();
            if (acted == PSII_ACT_NONE && (edge & PAD_C))
                acted = psii_menu_activate(&menu, cfg, &facts);
            else if (acted == PSII_ACT_NONE && (edge & PAD_B))
                acted = psii_menu_back(&menu, cfg, &facts);
            else if (dirs && (edge & dirs || (pad_rep && now - pad_rep >= 200))) {
                if (dirs & PAD_UP) psii_menu_move(&menu, -1);
                else if (dirs & PAD_DOWN) psii_menu_move(&menu, +1);
                else if (dirs & PAD_LEFT) acted = psii_menu_adjust(&menu, cfg, &facts, -1);
                else if (dirs & PAD_RIGHT) acted = psii_menu_adjust(&menu, cfg, &facts, +1);
                pad_rep = now;
            }
            if (!dirs) pad_rep = 0;
            pad_prev = bits;
        }

        if (acted == PSII_ACT_APPLY) {
            psii_wide_set(cfg->widescreen);
            psii_modern_set(cfg->modern_menus);
            psii_touch_set_opacity(cfg->win.touch_opacity / 100.f);
#if !defined(__ANDROID__) && !defined(PSII_SWITCH)
            SDL_SetWindowFullscreen(host->win, cfg->win.fullscreen);
#endif
            psii_launcher_cfg_save(cfg);
        } else if (acted == PSII_ACT_QUIT || (acted == PSII_ACT_BACK && !host->android)) {
            psii_launcher_cfg_save(cfg);
            return 0;
        } else if (acted == PSII_ACT_BACK && host->android) {
            psii_launcher_cfg_save(cfg);
#ifdef __ANDROID__
            psii_android_move_to_back();
#endif
        } else if (acted == PSII_ACT_START) {
            if (begin_start(cfg, host, &facts, save_out, save_n)) {
                if (locked[0]) copy_text(save_out, save_n, locked);
                psii_launcher_cfg_save(cfg);
                return 1;
            }
            copy_text(facts.status, sizeof facts.status, host->status);
            psii_menu_open(&menu, cfg, &facts, menu.page, PSII_ROW_START);
        } else if (acted == PSII_ACT_PICK_ROM) {
#ifdef PSII_SWITCH
            char list[ROM_MAX + 1][256];
            int n = rom_candidates(list);
            if (n == 0) {
                copy_text(host->status, sizeof host->status,
                          "No ROM found. Put the Rev A ROM at switch/psii/psii.bin, or in switch/psii/roms/.");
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
            psii_menu_open(&menu, cfg, &facts, PSII_PAGE_GAME, PSII_ROW_ROM);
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
                psii_menu_open(&menu, cfg, &facts, PSII_PAGE_GAME, PSII_ROW_ROM);
            }
#endif
#ifndef PSII_SWITCH
        } else if (acted == PSII_ACT_PICK_DIR) {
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
                if (!psii_resolve_save_path_in(NULL, rom[0] ? rom : NULL, dialog_path, new_save, sizeof new_save)) {
                    copy_text(host->status, sizeof host->status, "Could not use that folder.");
                } else if (psii_resolve_save_path_in(NULL, rom[0] ? rom : NULL,
                                                     cfg->save_dir[0] ? cfg->save_dir : NULL,
                                                     old_save, sizeof old_save) &&
                           !psii_save_file_ok(new_save) && psii_save_file_ok(old_save)) {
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
                    psii_menu_open(&menu, cfg, &facts, PSII_PAGE_COPY, PSII_ROW_YES);
                } else {
                    refresh_facts(&facts, cfg, host);
                    if (locked[0]) apply_locked_save(&facts, locked);
                    if (host->status[0]) copy_text(facts.status, sizeof facts.status, host->status);
                    psii_menu_open(&menu, cfg, &facts, PSII_PAGE_GAME, PSII_ROW_SAVE);
                }
            } else if (st == 4) {
                copy_text(host->status, sizeof host->status, "The folder dialog failed.");
                copy_text(facts.status, sizeof facts.status, host->status);
                psii_menu_open(&menu, cfg, &facts, PSII_PAGE_GAME, PSII_ROW_SAVE);
            }
#endif
        } else if (acted == PSII_ACT_COPY_YES || acted == PSII_ACT_COPY_NO) {
            if (acted == PSII_ACT_COPY_YES && pending_dir[0]) {
                if (!psii_copy_save_file(old_save, new_save))
                    copy_text(host->status, sizeof host->status, "The save could not be copied. The new folder is still the one that will be used.");
            }
            if (pending_dir[0]) accept_dir(cfg, pending_dir);
            pending_dir[0] = 0;
            refresh_facts(&facts, cfg, host);
            if (locked[0]) apply_locked_save(&facts, locked);
            if (host->status[0]) copy_text(facts.status, sizeof facts.status, host->status);
            psii_menu_open(&menu, cfg, &facts, PSII_PAGE_GAME, PSII_ROW_SAVE);
#ifndef PSII_SWITCH
        } else if (acted == PSII_ACT_PICK_MUSIC || acted == PSII_ACT_PICK_XLAT) {
            int music = acted == PSII_ACT_PICK_MUSIC;
            dialog_path[0] = 0;
            SDL_SetAtomicInt(&dialog_state, 1);
            SDL_ShowOpenFileDialog(on_dialog, NULL, host->win,
                                   music ? music_filters : xlat_filters, 2, NULL, false);
            int st = pump_dialog(host->ren, NULL, NULL);
            if (st < 0) return 0;
            if (st == 2) {
                char local[4096];
                int drop = 0;
                int copied = 0;
                local[0] = 0;
#ifdef __ANDROID__
                char root[4096];
                if (psii_data_dir(root, sizeof root) &&
                    snprintf(local, sizeof local, "%s/import.tmp", root) < (int)sizeof local &&
                    psii_android_copy_uri(dialog_path, local)) {
                    drop = 1;
                    copied = 1;
                } else {
                    if (local[0]) remove(local);
                    copy_text(host->status, sizeof host->status, "That file could not be copied.");
                }
#else
                copied = snprintf(local, sizeof local, "%s", dialog_path) > 0 &&
                         (size_t)strlen(dialog_path) < sizeof local;
                if (!copied) copy_text(host->status, sizeof host->status, "That path is too long.");
#endif
                if (copied) {
                    char id[PSII_MOD_NAME];
                    char err[192];
                    id[0] = 0;
                    err[0] = 0;
                    int ok;
                    if (music) {
                        ok = psii_mods_install_music(local, id, sizeof id, err, sizeof err);
                    } else {
                        char rom[4096];
                        rom[0] = 0;
                        current_rom(cfg, host, rom, sizeof rom);
                        ok = psii_mods_install_xlat(local, rom, id, sizeof id, err, sizeof err);
                    }
                    if (drop) remove(local);
                    if (!ok)
                        copy_text(host->status, sizeof host->status,
                                  err[0] ? err : "That file could not be installed.");
                    else if (music) {
                        copy_text(cfg->music_pack, sizeof cfg->music_pack, id);
                        copy_text(host->status, sizeof host->status,
                                  "Installed. Name song files by id, such as 81.wav. PSII_MUSIC_LOG=1 prints each song.");
                        psii_launcher_cfg_save(cfg);
                    } else {
                        copy_text(cfg->xlat_patch, sizeof cfg->xlat_patch, id);
                        host->status[0] = 0;
                        psii_launcher_cfg_save(cfg);
                    }
                }
            } else if (st == 4) {
                copy_text(host->status, sizeof host->status, "The file dialog failed.");
            }
            refresh_facts(&facts, cfg, host);
            if (locked[0]) apply_locked_save(&facts, locked);
            if (host->status[0]) copy_text(facts.status, sizeof facts.status, host->status);
            psii_menu_open(&menu, cfg, &facts, PSII_PAGE_MODS,
                           music ? PSII_ROW_MUSIC_ADD : PSII_ROW_XLAT_ADD);
#endif
        } else if (acted == PSII_ACT_EXPORT) {
#ifdef __ANDROID__
            char save[4096];
            char rom[4096];
            rom[0] = 0;
            current_rom(cfg, host, rom, sizeof rom);
            if (psii_resolve_save_path_in(locked[0] ? locked : NULL, rom, NULL, save, sizeof save) &&
                psii_save_file_ok(save)) {
                dialog_path[0] = 0;
                SDL_SetAtomicInt(&dialog_state, 1);
                static const SDL_DialogFileFilter filt[] = {{"Save", "sram"}, {"All files", "*"}};
                SDL_ShowSaveFileDialog(on_dialog, NULL, host->win, filt, 2, "psii.sram");
                int st = pump_dialog(host->ren, NULL, NULL);
                if (st < 0) return 0;
                if (st == 2 && !psii_android_export_file(save, dialog_path))
                    copy_text(host->status, sizeof host->status, "The save could not be copied.");
                else if (st == 2)
                    host->status[0] = 0;
            }
            if (host->status[0]) copy_text(facts.status, sizeof facts.status, host->status);
            psii_menu_open(&menu, cfg, &facts, PSII_PAGE_GAME, PSII_ROW_EXPORT);
#else
            (void)0;
#endif
        }
    }
}
