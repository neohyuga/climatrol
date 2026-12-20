#include "modern_draw.h"
#include "modern.h"
#include "uifont.h"

#include <stdio.h>
#include <string.h>

/* Everything is laid out in the game's own units (the picture is 224 high) and scaled by k. */
typedef struct { Uint8 r, g, b; } Rgb;

static const Rgb GOLD = {212, 175, 55}, CREAM = {232, 226, 208}, DIM = {132, 138, 160}, GREEN = {120, 220, 140};

static void fill(SDL_Renderer *ren, float x, float y, float w, float h, int r, int g, int b, int a) {
    SDL_SetRenderDrawColor(ren, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
    SDL_FRect rc = {x, y, w, h};
    SDL_RenderFillRect(ren, &rc);
}

static void frame(SDL_Renderer *ren, float x, float y, float w, float h, float t, Rgb c, int a) {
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

static void draw_card(SDL_Renderer *ren, float k, float x, float y, float w, float h, int idx, const PsiiSlotCard *c,
                      int selected, int al) {
    int a = al;
    Rgb accent = c->newest ? GREEN : GOLD;
    if (selected) {
        fill(ren, x, y, w, h, 40, 50, 92, a * 245 / 255);
        frame(ren, x, y, w, h, 1.5f * k, accent, a);
        fill(ren, x, y, 4.f * k, h, accent.r, accent.g, accent.b, a);
    } else {
        fill(ren, x, y, w, h, 20, 24, 44, a * 225 / 255);
        frame(ren, x, y, w, h, 1.f * k, (Rgb){58, 64, 96}, a);
    }
    char num[4];
    snprintf(num, sizeof num, "%d", idx + 1);
    text(ren, x + 14.f * k, y + (h - 20.f * k) / 2.f - 1.f * k, 20.f * k, num, c->present ? accent : DIM, a);
    float tx = x + 38.f * k;
    if (!c->present) {
        text(ren, tx, y + (h - 12.f * k) / 2.f, 12.f * k, "Empty slot", DIM, a);
        return;
    }
    char names[96] = "", sub[96];
    for (int i = 0; i < c->members; i++) {
        size_t used = strlen(names);
        snprintf(names + used, sizeof names - used, "%s%s", i ? ", " : "", c->names[i]);
    }
    if (!names[0]) snprintf(names, sizeof names, "Party");
    snprintf(sub, sizeof sub, "Lv %d   |   %s", c->members ? c->levels[0] : 0, planet_name(c->planet));
    text(ren, tx, y + 5.f * k, 12.5f * k, names, CREAM, a);
    text(ren, tx, y + 21.f * k, 10.f * k, sub, DIM, a);
    /* the date, right aligned, on two lines; green when this is the newest */
    char day[16] = "", clock[16] = "";
    if (c->dated && strlen(c->when) >= 16) {
        snprintf(day, sizeof day, "%.10s", c->when);
        snprintf(clock, sizeof clock, "%.5s", c->when + 11);
    }
    float rx = x + w - 10.f * k;
    if (day[0]) {
        Rgb dc = c->newest ? GREEN : CREAM;
        float dx = rx - tw(day, 10.f * k);
        text(ren, dx, y + 6.f * k, 10.f * k, day, dc, a);
        if (c->newest) text(ren, dx - tw("LATEST", 7.5f * k) - 6.f * k, y + 8.f * k, 7.5f * k, "LATEST", GREEN, a);
        text(ren, rx - tw(clock, 12.f * k), y + 19.f * k, 12.f * k, clock, dc, a);
    } else {
        text(ren, rx - tw("no date", 9.f * k), y + 14.f * k, 9.f * k, "no date", DIM, a);
    }
}

void psii_modern_draw(SDL_Renderer *ren, const SDL_FRect *game) {
    const PsiiModernSlots *s = psii_modern_slots();
    if (!s || s->shown <= 0.f) return;
    psii_font_init(ren);
    SDL_BlendMode old;
    SDL_GetRenderDrawBlendMode(ren, &old);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    float k = game->h / 224.f;
    int al = (int)(s->shown * 255.f);
    fill(ren, game->x, game->y, game->w, game->h, 6, 8, 20, al);

    float W = 292.f * k;
    float H = 38.f * k, gap = 5.f * k;
    float total = 26.f * k + 4 * H + 3 * gap;
    float x = game->x + (game->w - W) / 2.f;
    float y = game->y + (game->h - total) / 2.f;
    text(ren, x, y, 14.f * k, s->saving ? "Save game" : "Load game", GOLD, al);
    text(ren, x + W - tw("Choose a slot", 9.f * k), y + 4.f * k, 9.f * k, "Choose a slot", DIM, al);
    fill(ren, x, y + 21.f * k, W, 1.f * k, 212, 175, 55, al * 140 / 255);
    float cy = y + 26.f * k;
    for (int i = 0; i < 4; i++, cy += H + gap)
        draw_card(ren, k, x, cy, W, H, i, &s->card[i], i == s->selected, al);
    SDL_SetRenderDrawBlendMode(ren, old);
}
