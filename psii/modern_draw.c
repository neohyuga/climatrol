#include "modern_draw.h"
#include "modern.h"
#include "m68k.h"
#include "uifont.h"
#include "quicksave.h"

#include <stdio.h>
#include <string.h>

/* Laid out in the game's own units (the picture is 224 high) and scaled by k. */
typedef struct { Uint8 r, g, b; } Rgb;

static const Rgb GOLD = {212, 175, 55}, CREAM = {232, 226, 208}, DIM = {132, 138, 160}, GREEN = {120, 220, 140};

static void fill(SDL_Renderer *ren, float x, float y, float w, float h, int r, int g, int b, int a) {
    SDL_SetRenderDrawColor(ren, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
    SDL_FRect rc = {x, y, w, h};
    SDL_RenderFillRect(ren, &rc);
}

static void frame_box(SDL_Renderer *ren, float x, float y, float w, float h, float t, Rgb c, int a) {
    fill(ren, x, y, w, t, c.r, c.g, c.b, a);
    fill(ren, x, y + h - t, w, t, c.r, c.g, c.b, a);
    fill(ren, x, y + t, t, h - 2 * t, c.r, c.g, c.b, a);
    fill(ren, x + w - t, y + t, t, h - 2 * t, c.r, c.g, c.b, a);
}

static void text(SDL_Renderer *ren, float x, float y, float px, const char *s, Rgb c, int a) {
    psii_font_draw(ren, x, y, px / PSII_FONT_PX, s, c.r, c.g, c.b, a);
}

static float tw(const char *s, float px) { return psii_font_width(s, px / PSII_FONT_PX); }

static const char *planet_name(int p) { return p == 0 ? "Motavia" : p == 1 ? "Dezolis" : "Algo"; }

/* Portraits. The ROM stores each one the way DecompressToVDP does (32-byte chunks, a 4-byte bitfield,
 * high bit first) and the way this port's VDP reads a tile: packed nibbles, high nibble on the even pixel.
 * RolfPortraitArt is $346C8; the other seven follow. Palettes are 16 Genesis colours at Pal_RolfPortrait
 * $12404, 32 bytes apart. The plane map is 10 by 12 at $150C4, stride $78; the first and last rows are the
 * window border. Rolf's tile indexes start at $A0. The others start at 0. */
static const unsigned k_art[8] = {
    0x346C8u, 0x34F6Au, 0x35798u, 0x35EDAu, 0x3664Eu, 0x36D76u, 0x3751Au, 0x37C4Eu
};
#define PORTRAIT_PAL  0x12404u
#define PORTRAIT_MAP  0x150C4u
#define PORTRAIT_STRIDE 0x78u
#define PORTRAIT_PX 80

static uint32_t portrait_px[8][PORTRAIT_PX * PORTRAIT_PX];
static int portrait_ready[8];
static SDL_Texture *portrait_tex[8];
static SDL_Renderer *portrait_ren;

static int decompress(const uint8_t *src, unsigned src_n, uint8_t *dst, unsigned dst_n) {
    unsigned sp = 0, dp = 0;
    while (sp < src_n && dp + 32 <= dst_n) {
        unsigned repeat = src[sp++];
        if (repeat == 0xFF) return (int)dp;
        uint8_t buf[32] = {0};
        uint32_t total = 0;
        for (unsigned r = 0; r < repeat; r++) {
            if (sp + 5 > src_n) return 0;
            uint8_t copy = src[sp++];
            uint32_t bits = (uint32_t)src[sp] << 24 | (uint32_t)src[sp + 1] << 16 |
                            (uint32_t)src[sp + 2] << 8 | src[sp + 3];
            sp += 4;
            total |= bits;
            for (int i = 0; i < 32; i++)
                if (bits & (1u << (31 - i))) buf[i] = copy;
        }
        if (total != 0xFFFFFFFFu) {
            for (int i = 0; i < 32; i++) {
                if (total & (1u << (31 - i))) continue;
                if (sp >= src_n) return 0;
                buf[i] = src[sp++];
            }
        }
        memcpy(dst + dp, buf, 32);
        dp += 32;
    }
    return (int)dp;
}

static int cram_rgb(unsigned pal, int index, int *pr, int *pg, int *pb) {
    unsigned a = pal + (unsigned)index * 2u;
    if (!m68k_rom || a + 1 >= m68k_rom_size) return 0;
    unsigned w = (unsigned)m68k_rom[a] << 8 | m68k_rom[a + 1];
    int r = (int)(w >> 1) & 7, g = (int)(w >> 5) & 7, b = (int)(w >> 9) & 7;
    *pr = r * 255 / 7;
    *pg = g * 255 / 7;
    *pb = b * 255 / 7;
    return 1;
}

static void build_portrait(int id) {
    portrait_ready[id] = 0;
    if (id < 0 || id > 7 || !m68k_rom) return;
    unsigned art = k_art[id];
    unsigned avail = art < m68k_rom_size ? m68k_rom_size - art : 0;
    if (avail > 4096) avail = 4096;
    uint8_t tiles[128 * 32];
    int got = decompress(m68k_rom + art, avail, tiles, sizeof tiles);
    int tiles_n = got / 32;
    if (tiles_n < 1) return;
    unsigned map = PORTRAIT_MAP + (unsigned)id * PORTRAIT_STRIDE;
    if (map + 120 > m68k_rom_size) return;
    int base = id == 0 ? 0xA0 : 0;
    for (int i = 0; i < PORTRAIT_PX * PORTRAIT_PX; i++) portrait_px[id][i] = 0;
    for (int row = 1; row <= 10; row++) {
        for (int col = 0; col < 10; col++) {
            int ti = (int)m68k_rom[map + (unsigned)row * 10u + (unsigned)col] - base;
            if (ti < 0 || ti >= tiles_n) continue;
            const uint8_t *tile = tiles + ti * 32;
            for (int ty = 0; ty < 8; ty++) {
                for (int tx = 0; tx < 8; tx++) {
                    uint8_t b = tile[ty * 4 + (tx >> 1)];
                    int px = (tx & 1) ? (b & 0x0F) : (b >> 4);
                    if (!px) continue;
                    int r, g, bl;
                    if (!cram_rgb(PORTRAIT_PAL + (unsigned)id * 32u, px, &r, &g, &bl)) continue;
                    int x = col * 8 + tx;
                    int y = (row - 1) * 8 + ty;
                    portrait_px[id][y * PORTRAIT_PX + x] = 0xFF000000u | ((unsigned)r << 16) | ((unsigned)g << 8) | (unsigned)bl;
                }
            }
        }
    }
    portrait_ready[id] = 1;
}

static SDL_Texture *portrait_texture(SDL_Renderer *ren, int id) {
    if (portrait_ren != ren) {
        for (int i = 0; i < 8; i++) portrait_tex[i] = NULL;
        portrait_ren = ren;
    }
    if (id < 0 || id > 7) return NULL;
    if (!portrait_ready[id]) build_portrait(id);
    if (!portrait_ready[id]) return NULL;
    if (!portrait_tex[id]) {
        portrait_tex[id] = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC,
                                              PORTRAIT_PX, PORTRAIT_PX);
        if (!portrait_tex[id]) return NULL;
        SDL_SetTextureBlendMode(portrait_tex[id], SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(portrait_tex[id], SDL_SCALEMODE_NEAREST);
        SDL_UpdateTexture(portrait_tex[id], NULL, portrait_px[id], PORTRAIT_PX * 4);
    }
    return portrait_tex[id];
}

static const char *slot_title(const PsiiModernSlots *s) {
    if (s->purpose == 2) return "Erase game";
    if (s->purpose == 1 || s->saving) return "Save game";
    return "Load game";
}

static void draw_card(SDL_Renderer *ren, float k, const PsiiModernBox *box, int idx, const PsiiSlotCard *c,
                      int selected, int al) {
    float x = box->x, y = box->y, w = box->w, h = box->h;
    Rgb accent = c->newest ? GREEN : GOLD;
    if (selected) {
        fill(ren, x, y, w, h, 40, 50, 92, al * 245 / 255);
        frame_box(ren, x, y, w, h, 1.5f * k, accent, al);
        fill(ren, x, y, 4.f * k, h, accent.r, accent.g, accent.b, al);
    } else {
        fill(ren, x, y, w, h, 20, 24, 44, al * 225 / 255);
        frame_box(ren, x, y, w, h, 1.f * k, (Rgb){58, 64, 96}, al);
    }
    char num[4];
    snprintf(num, sizeof num, "%d", idx + 1);
    text(ren, x + 10.f * k, y + (h - 18.f * k) / 2.f, 18.f * k, num, c->present ? accent : DIM, al);
    int face = c->present && c->lead >= 0 && c->lead <= 7;
    if (face) {
        SDL_Texture *t = portrait_texture(ren, c->lead);
        float ps = 36.f * k;
        SDL_FRect dst = {x + 30.f * k, y + (h - ps) / 2.f, ps, ps};
        if (t) {
            SDL_SetTextureAlphaMod(t, (Uint8)al);
            SDL_RenderTexture(ren, t, NULL, &dst);
        }
    }
    float tx = x + (face ? 72.f : 36.f) * k;
    if (!c->present) {
        text(ren, tx, y + (h - 12.f * k) / 2.f, 12.f * k, "Empty slot", DIM, al);
        return;
    }
    char names[96] = "", sub[96];
    for (int i = 0; i < c->members; i++) {
        size_t used = strlen(names);
        snprintf(names + used, sizeof names - used, "%s%s", i ? ", " : "", c->names[i]);
    }
    if (!names[0]) snprintf(names, sizeof names, "Party");
    snprintf(sub, sizeof sub, "Lv %d   |   %s", c->members ? c->levels[0] : 0, planet_name(c->planet));
    text(ren, tx, y + 8.f * k, 12.f * k, names, CREAM, al);
    text(ren, tx, y + 24.f * k, 10.f * k, sub, DIM, al);
    char day[16] = "", clock[16] = "";
    if (c->dated && strlen(c->when) >= 16) {
        snprintf(day, sizeof day, "%.10s", c->when);
        snprintf(clock, sizeof clock, "%.5s", c->when + 11);
    }
    float rx = x + w - 10.f * k;
    if (day[0]) {
        Rgb dc = c->newest ? GREEN : CREAM;
        float dx = rx - tw(day, 10.f * k);
        text(ren, dx, y + 8.f * k, 10.f * k, day, dc, al);
        if (c->newest) text(ren, dx - tw("LATEST", 7.5f * k) - 6.f * k, y + 10.f * k, 7.5f * k, "LATEST", GREEN, al);
        text(ren, rx - tw(clock, 12.f * k), y + 24.f * k, 12.f * k, clock, dc, al);
    } else {
        text(ren, rx - tw("no date", 9.f * k), y + (h - 9.f * k) / 2.f, 9.f * k, "no date", DIM, al);
    }
}

static void draw_slots(SDL_Renderer *ren, const SDL_FRect *game, const PsiiModernSlots *s) {
    float k = game->h / 224.f;
    int al = (int)(s->shown * 255.f);
    if (al < 0) al = 0;
    if (al > 255) al = 255;
    fill(ren, game->x, game->y, game->w, game->h, 6, 8, 20, al);
    PsiiModernBox box[4];
    psii_modern_slot_boxes(game->x, game->y, game->w, game->h, box);
    float x = box[0].x;
    float y = box[0].y - PSII_SLOT_HEAD * k;
    const char *title = slot_title(s);
    text(ren, x, y, 14.f * k, title, GOLD, al);
    const char *note = s->note[0] ? s->note : "Choose a slot";
    text(ren, x + box[0].w - tw(note, 9.f * k), y + 4.f * k, 9.f * k, note, DIM, al);
    fill(ren, x, box[0].y - 5.f * k, box[0].w, 1.f * k, 212, 175, 55, al * 140 / 255);
    for (int i = 0; i < 4; i++)
        draw_card(ren, k, &box[i], i, &s->card[i], i == s->selected, al);
}

/* Battle menus: the scene stays visible (slightly dimmed) and a compact panel sits at the right, just above the status bar. */
static void draw_battle(SDL_Renderer *ren, const SDL_FRect *game, const PsiiModernList *m) {
    float k = game->h / 224.f;
    int al = (int)(m->shown * 255.f);
    if (al < 0) al = 0;
    if (al > 255) al = 255;
    fill(ren, game->x, game->y, game->w, game->h, 4, 6, 18, al * 130 / 255);
    int rows = m->rows < 0 ? 0 : m->rows > PSII_MODERN_ROWS ? PSII_MODERN_ROWS : m->rows;
    int hint = m->hint[0] != 0;
    float W = 112.f * k;
    if (m->horizontal) {
        /* one row of buttons: the game moves this cursor with Left and Right */
        float pill = 0.f;
        for (int i = 0; i < rows; i++) if (tw(m->row[i].left, 13.f * k) + 16.f * k > pill) pill = tw(m->row[i].left, 13.f * k) + 16.f * k;
        float gapx = 4.f * k;
        float bw = rows * pill + (rows > 1 ? (rows - 1) * gapx : 0.f) + 16.f * k;
        float hw = (hint ? tw(m->hint, 11.f * k) : 0.f) + 24.f * k;
        if (hw > bw) bw = hw;
        float head2 = 26.f * k + (hint ? 13.f * k : 0.f);
        float total2 = head2 + 22.f * k + 10.f * k;
        float x2 = game->x + game->w - bw - 8.f * k;
        float y2 = game->y + 165.f * k - total2;
        fill(ren, x2, y2, bw, total2, 12, 16, 40, al * 238 / 255);
        frame_box(ren, x2, y2, bw, total2, 1.5f * k, GOLD, al);
        text(ren, x2 + 12.f * k, y2 + 6.f * k, 14.f * k, m->title, GOLD, al);
        fill(ren, x2 + 8.f * k, y2 + 23.f * k, bw - 16.f * k, 1.f * k, 212, 175, 55, al * 140 / 255);
        float ly2 = y2 + 28.f * k;
        if (hint) {
            text(ren, x2 + 12.f * k, ly2 - 2.f * k, 11.f * k, m->hint, DIM, al);
            ly2 += 13.f * k;
        }
        float px = x2 + (bw - (rows * pill + (rows > 1 ? (rows - 1) * gapx : 0.f))) / 2.f;
        for (int i = 0; i < rows; i++) {
            int on = i == m->selected;
            if (on) {
                fill(ren, px, ly2, pill, 22.f * k, 44, 56, 104, al * 240 / 255);
                frame_box(ren, px, ly2, pill, 22.f * k, 1.f * k, GOLD, al);
            }
            text(ren, px + (pill - tw(m->row[i].left, 13.f * k)) / 2.f, ly2 + 4.5f * k, 13.f * k, m->row[i].left,
                 on ? CREAM : (Rgb){196, 200, 214}, al);
            px += pill + gapx;
        }
        return;
    }
    for (int i = 0; i < rows; i++) {
        float need = (tw(m->row[i].left, 13.f * k) + (m->row[i].right[0] ? tw(m->row[i].right, 12.f * k) + 24.f * k : 0.f) +
                      32.f * k);
        if (need > W) W = need;
    }
    if (hint && tw(m->hint, 11.f * k) + 24.f * k > W) W = tw(m->hint, 11.f * k) + 24.f * k;
    if (W > game->w - 16.f * k) W = game->w - 16.f * k;
    float head = 26.f * k + (hint ? 13.f * k : 0.f);
    float avail = 196.f * k - head - 14.f * k;
    float row_h = 19.f * k, gap = 2.f * k;
    if (rows > 0 && rows * (row_h + gap) > avail) {
        row_h = avail / (float)rows - gap;
    }
    float total = head + (rows > 0 ? rows * (row_h + gap) : 0.f) + 10.f * k;
    /* right edge, resting on the status bar: the enemies and the party stay in view on the left */
    float x = game->x + game->w - W - 8.f * k;
    float y = game->y + 165.f * k - total;
    if (y < game->y + 6.f * k) y = game->y + 6.f * k;
    fill(ren, x, y, W, total, 12, 16, 40, al * 238 / 255);
    frame_box(ren, x, y, W, total, 1.5f * k, GOLD, al);
    text(ren, x + 12.f * k, y + 6.f * k, 14.f * k, m->title, GOLD, al);
    fill(ren, x + 8.f * k, y + 23.f * k, W - 16.f * k, 1.f * k, 212, 175, 55, al * 140 / 255);
    float ly = y + 28.f * k;
    if (hint) {
        text(ren, x + 12.f * k, ly - 2.f * k, 11.f * k, m->hint, DIM, al);
        ly += 13.f * k;
    }
    for (int i = 0; i < rows; i++) {
        const PsiiModernRow *r = &m->row[i];
        int on = i == m->selected;
        if (on) {
            fill(ren, x + 6.f * k, ly, W - 12.f * k, row_h, 44, 56, 104, al * 240 / 255);
            fill(ren, x + 6.f * k, ly, 3.f * k, row_h, GOLD.r, GOLD.g, GOLD.b, al);
        }
        float ty = ly + (row_h - 13.f * k) / 2.f;
        text(ren, x + 16.f * k, ty, 13.f * k, r->left, on ? CREAM : (Rgb){196, 200, 214}, al);
        if (r->right[0]) {
            Rgb c = r->mark ? GREEN : on ? GOLD : DIM;
            text(ren, x + W - 14.f * k - tw(r->right, 12.f * k), ty + 0.5f * k, 12.f * k, r->right, c, al);
        }
        ly += row_h + gap;
    }
}

static void draw_list(SDL_Renderer *ren, const SDL_FRect *game, const PsiiModernList *m) {
    if (m->kind == PSII_MODERN_BATTLE) { draw_battle(ren, game, m); return; }
    float k = game->h / 224.f;
    int al = (int)(m->shown * 255.f);
    if (al < 0) al = 0;
    if (al > 255) al = 255;
    fill(ren, game->x, game->y, game->w, game->h, 6, 8, 20, al);
    int rows = m->rows;
    if (rows < 0) rows = 0;
    if (rows > PSII_MODERN_ROWS) rows = PSII_MODERN_ROWS;
    float W = 300.f * k;
    float row_h = 15.f * k, gap = 2.f * k;
    int money = m->money[0] != 0;
    int hint = m->hint[0] != 0;
    float head = 24.f * k + (money ? 13.f * k : 0.f) + (hint ? 12.f * k : 0.f);
    float total = head + (rows > 0 ? rows * row_h + (rows - 1) * gap : 0.f);
    float x = game->x + (game->w - W) / 2.f;
    float y = game->y + (game->h - total) / 2.f;
    if (y < game->y + 6.f * k) y = game->y + 6.f * k;
    text(ren, x, y, 14.f * k, m->title, GOLD, al);
    fill(ren, x, y + 20.f * k, W, 1.f * k, 212, 175, 55, al * 140 / 255);
    float ly = y + 24.f * k;
    if (money) {
        text(ren, x, ly, 11.f * k, m->money, CREAM, al);
        ly += 13.f * k;
    }
    if (hint) {
        text(ren, x, ly, 10.f * k, m->hint, DIM, al);
        ly += 12.f * k;
    }
    for (int i = 0; i < rows; i++) {
        const PsiiModernRow *r = &m->row[i];
        int on = i == m->selected;
        if (on) {
            fill(ren, x, ly, W, row_h, 40, 50, 92, al * 230 / 255);
            fill(ren, x, ly, 3.f * k, row_h, GOLD.r, GOLD.g, GOLD.b, al);
        }
        float ty = ly + (row_h - 12.f * k) / 2.f;
        text(ren, x + 12.f * k, ty, 12.f * k, r->left, on ? CREAM : CREAM, al);
        if (r->right[0]) {
            Rgb c = r->mark ? GREEN : DIM;
            text(ren, x + W - 12.f * k - tw(r->right, 11.f * k), ty, 11.f * k, r->right, c, al);
        }
        ly += row_h + gap;
    }
}

void psii_modern_draw(SDL_Renderer *ren, const SDL_FRect *game) {
    const PsiiModernSlots *s = psii_modern_slots();
    const PsiiModernList *m = psii_modern_list();
    int slots_up = s && s->shown > 0.f;
    int list_up = m && m->shown > 0.f;
    const char *banner = psii_quicksave_banner();
    if (banner && !slots_up) {
        float k = game->h / 224.f;
        float w = tw(banner, 12.f * k) + 24.f * k;
        float x = game->x + (game->w - w) / 2.f, y = game->y + 10.f * k;
        SDL_BlendMode old0;
        SDL_GetRenderDrawBlendMode(ren, &old0);
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        psii_font_init(ren);
        fill(ren, x, y, w, 22.f * k, 12, 16, 40, 235);
        frame_box(ren, x, y, w, 22.f * k, 1.f * k, GOLD, 255);
        text(ren, x + 12.f * k, y + 5.f * k, 12.f * k, banner, CREAM, 255);
        SDL_SetRenderDrawBlendMode(ren, old0);
    }
    if (!slots_up && !list_up) return;
    psii_font_init(ren);
    SDL_BlendMode old;
    SDL_GetRenderDrawBlendMode(ren, &old);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    if (slots_up) draw_slots(ren, game, s);
    else draw_list(ren, game, m);
    SDL_SetRenderDrawBlendMode(ren, old);
}
