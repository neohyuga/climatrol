#include "launcher_art.h"

#include <math.h>
#include <stddef.h>
#include <string.h>
#include <stdint.h>

typedef struct {
    float r, g, b;
} Rgb;

static float clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }

static float smooth(float a, float b, float v) {
    float t = clamp01((v - a) / (b - a));
    return t * t * (3.f - 2.f * t);
}

static Rgb mix(Rgb a, Rgb b, float t) {
    return (Rgb){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

static Rgb rgb(int r, int g, int b) { return (Rgb){(float)r, (float)g, (float)b}; }

static float hash2(int x, int y) {
    uint32_t n = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (float)((n ^ (n >> 16)) & 0xFFFFu) / 65535.f;
}

static float value_noise(float x, float y) {
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - (float)ix, fy = y - (float)iy;
    fx = fx * fx * (3.f - 2.f * fx);
    fy = fy * fy * (3.f - 2.f * fy);
    float a = hash2(ix, iy), b = hash2(ix + 1, iy), c = hash2(ix, iy + 1), d = hash2(ix + 1, iy + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

static float fbm(float x, float y) {
    float v = 0.f, amp = 0.5f;
    for (int i = 0; i < 4; i++) {
        v += value_noise(x, y) * amp;
        x *= 2.03f;
        y *= 2.03f;
        amp *= 0.5f;
    }
    return v;
}

/* A lit sphere. x, y, r in units of the picture's height; the light comes from the lower left. */
static Rgb planet(Rgb under, float x, float y, float cx, float cy, float r, float px, Rgb lit, Rgb dark,
                  Rgb air, int seed) {
    float dx = (x - cx) / r, dy = (y - cy) / r;
    float d = sqrtf(dx * dx + dy * dy);
    if (d > 1.6f) return under;
    Rgb c = mix(under, air, 0.42f * (1.f - smooth(1.f, 1.6f, d)) * smooth(0.9f, 1.f, d));
    float edge = clamp01((1.f - d) * r / px + 0.5f);
    if (edge <= 0.f) return c;
    float nz = sqrtf(clamp01(1.f - d * d));
    float light = clamp01(-0.62f * dx + 0.48f * dy + 0.62f * nz);
    float land = fbm(dx * 2.6f + (float)seed + dy * 0.6f, dy * 5.0f + (float)seed);
    Rgb s = mix(dark, lit, smooth(0.05f, 0.95f, light));
    s = mix(s, mix(s, rgb(255, 255, 255), 0.30f), smooth(0.45f, 0.68f, land) * light);
    s = mix(s, air, 0.55f * powf(1.f - nz, 2.f));
    return mix(c, s, edge);
}

static float ridge(float x, float base, float amp) {
    return base - amp * (0.6f * sinf(x * 5.1f + 0.7f) + 0.4f * sinf(x * 11.7f + 1.2f)) - amp * fbm(x * 14.f, 0.f);
}

/* The Mega Drive shows eight levels of red, green and blue. An ordered dither mixes neighbouring levels. */
static unsigned char level(float v, int x, int y) {
    static const unsigned char levels[8] = {0, 36, 72, 109, 145, 182, 218, 255};
    static const unsigned char bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    float at = clamp01(v / 255.f) * 7.f;
    int i = (int)at;
    if (i < 7 && at - (float)i > ((float)bayer[y & 3][x & 3] + 0.5f) / 16.f) i++;
    return levels[i];
}

void clim_art_background(unsigned char *out, int w, int h) {
    if (!out || w < 1 || h < 1) return;
    const float px = 1.f / (float)h;
    const float wide = (float)w / (float)h;
    const float tx = wide > 1.2f ? wide * 0.80f : wide * 0.72f;    /* the tower */
    const float top = 0.34f;
    const float horizon = 0.76f;
    for (int iy = 0; iy < h; iy++) {
        float y = ((float)iy + 0.5f) * px;
        for (int ix = 0; ix < w; ix++) {
            float x = ((float)ix + 0.5f) * px;

            Rgb c = mix(rgb(0, 0, 18), rgb(0, 0, 52), smooth(0.10f, 0.45f, y));
            c = mix(c, rgb(0, 0, 130), smooth(0.45f, horizon, y));

            c = planet(c, x, y, wide - 0.22f, 0.18f, 0.125f, px,
                       rgb(182, 218, 255), rgb(0, 36, 109), rgb(72, 145, 218), 3);
            c = planet(c, x, y, tx - 0.34f, 0.11f, 0.042f, px,
                       rgb(109, 218, 72), rgb(0, 54, 36), rgb(36, 145, 72), 11);

            /* the far range */
            if (y > ridge(x, 0.75f, 0.040f)) c = rgb(36, 0, 72);

            /* the floor of the battle screen: lines that close up towards the horizon, and rays */
            if (y > horizon) {
                float depth = y - horizon, above = depth - px;
                int line = above <= 0.f || (int)(0.55f / (depth + 0.03f)) != (int)(0.55f / (above + 0.03f));
                float k = 1.f / ((depth + 0.035f) * 0.55f);
                float here = (x - wide * 0.5f) * k, left = (x - px - wide * 0.5f) * k;
                if (floorf(here) != floorf(left)) line = 1;
                c = line ? rgb(0, 36, 182) : rgb(0, 0, 36);
                if (depth < px * 1.5f) c = rgb(72, 145, 255);
            }

            /* the tower: the light around its head, then the body, then the rings */
            {
                float dx = x - tx, dy = y - top;
                c = mix(c, rgb(72, 255, 255), clamp01(expf(-sqrtf(dx * dx + dy * dy) * 15.f) * 0.8f));
                if (y > top && y < 0.82f) {
                    float t = (y - top) / (0.82f - top);
                    float half = 0.008f + 0.040f * t * t;
                    if ((t > 0.26f && t < 0.30f) || (t > 0.60f && t < 0.64f)) half += 0.016f;
                    if (t > 0.94f) half += 0.030f;
                    if (fabsf(dx) <= half) {
                        c = dx < 0.f ? rgb(0, 109, 145) : rgb(0, 54, 82);
                        float wx = fabsf(dx) - half * 0.45f;
                        int row = (int)(y / 0.034f);
                        if (fabsf(wx) < px * 0.7f && fmodf(y, 0.034f) < px * 2.f && t > 0.10f && t < 0.92f &&
                            hash2(row, dx < 0.f) > 0.45f)
                            c = rgb(255, 255, 72);
                        if (half - fabsf(dx) < px && dx < 0.f) c = rgb(72, 182, 218);
                    }
                }
                if (y > top - 0.085f && y <= top && fabsf(dx) < px * 0.6f) c = rgb(182, 255, 255);
                {
                    float by = y - (top - 0.092f);
                    float d = sqrtf(dx * dx + by * by);
                    if (d < 0.012f) c = rgb(255, 255, 182);
                }
                for (int i = 0; i < 3; i++) {
                    float rx = 0.085f + 0.075f * (float)i, ry = rx * 0.24f;
                    float ex = dx / rx, ey = (y - (top + 0.012f * (float)i)) / ry;
                    float d = sqrtf(ex * ex + ey * ey);
                    if (d < 0.5f || d > 1.5f) continue;
                    float grad = sqrtf(ex * ex / (rx * rx) + ey * ey / (ry * ry)) / d;
                    /* the far side of a ring passes behind the tower */
                    if (ey < 0.f && fabsf(dx) < 0.012f && y > top) continue;
                    if (fabsf(d - 1.f) / grad < px * 0.55f) c = ey > 0.f ? rgb(109, 255, 255) : rgb(36, 145, 182);
                }
            }

            unsigned char *p = out + ((size_t)iy * (size_t)w + (size_t)ix) * 4;
            p[0] = level(c.r, ix, iy);
            p[1] = level(c.g, ix, iy);
            p[2] = level(c.b, ix, iy);
            p[3] = 255;

            /* stars last, so that the dither leaves them whole */
            if (y < 0.66f && p[0] == 0 && p[1] == 0 && p[2] <= 72) {
                float pick = hash2(ix, iy);
                if (pick > 0.9965f) p[0] = p[1] = p[2] = pick > 0.999f ? 255 : 145;
            }
        }
    }
}

/* Each glyph: 9 rows from the top of a capital, bit 4 the left column. */
static const unsigned char k_glyphs[95][9] = {
    { 0,  0,  0,  0,  0,  0,  0,  0,  0},  /* space */
    {16, 16, 16, 16, 16,  0, 16,  0,  0},  /* ! */
    {20, 20,  0,  0,  0,  0,  0,  0,  0},  /* " */
    {10, 10, 31, 10, 31, 10, 10,  0,  0},  /* # */
    { 4, 15, 20, 14,  5, 30,  4,  0,  0},  /* $ */
    {25, 26,  2,  4,  8, 11, 19,  0,  0},  /* % */
    {12, 18, 20,  8, 21, 18, 13,  0,  0},  /* & */
    {16, 16,  0,  0,  0,  0,  0,  0,  0},  /* ' */
    { 4,  8, 16, 16, 16,  8,  4,  0,  0},  /* ( */
    {16,  8,  4,  4,  4,  8, 16,  0,  0},  /* ) */
    { 0,  4, 21, 14, 21,  4,  0,  0,  0},  /* * */
    { 0,  4,  4, 31,  4,  4,  0,  0,  0},  /* + */
    { 0,  0,  0,  0,  0,  8,  8, 16,  0},  /* , */
    { 0,  0,  0, 30,  0,  0,  0,  0,  0},  /* - */
    { 0,  0,  0,  0,  0, 24, 24,  0,  0},  /* . */
    { 1,  1,  2,  4,  8, 16, 16,  0,  0},  /* slash */
    {14, 17, 19, 21, 25, 17, 14,  0,  0},  /* 0 */
    { 4, 12,  4,  4,  4,  4, 14,  0,  0},  /* 1 */
    {14, 17,  1,  2,  4,  8, 31,  0,  0},  /* 2 */
    {30,  1,  1, 14,  1,  1, 30,  0,  0},  /* 3 */
    { 2,  6, 10, 18, 31,  2,  2,  0,  0},  /* 4 */
    {31, 16, 30,  1,  1, 17, 14,  0,  0},  /* 5 */
    { 6,  8, 16, 30, 17, 17, 14,  0,  0},  /* 6 */
    {31,  1,  2,  4,  8,  8,  8,  0,  0},  /* 7 */
    {14, 17, 17, 14, 17, 17, 14,  0,  0},  /* 8 */
    {14, 17, 17, 15,  1,  2, 12,  0,  0},  /* 9 */
    { 0, 24, 24,  0, 24, 24,  0,  0,  0},  /* : */
    { 0,  0,  8,  0,  0,  8,  8, 16,  0},  /* ; */
    { 2,  4,  8, 16,  8,  4,  2,  0,  0},  /* < */
    { 0,  0, 30,  0, 30,  0,  0,  0,  0},  /* = */
    {16,  8,  4,  2,  4,  8, 16,  0,  0},  /* > */
    {14, 17,  1,  2,  4,  0,  4,  0,  0},  /* ? */
    {14, 17, 23, 21, 23, 16, 14,  0,  0},  /* @ */
    {14, 17, 17, 31, 17, 17, 17,  0,  0},  /* A */
    {30, 17, 17, 30, 17, 17, 30,  0,  0},  /* B */
    {14, 17, 16, 16, 16, 17, 14,  0,  0},  /* C */
    {28, 18, 17, 17, 17, 18, 28,  0,  0},  /* D */
    {31, 16, 16, 30, 16, 16, 31,  0,  0},  /* E */
    {31, 16, 16, 30, 16, 16, 16,  0,  0},  /* F */
    {14, 17, 16, 23, 17, 17, 15,  0,  0},  /* G */
    {17, 17, 17, 31, 17, 17, 17,  0,  0},  /* H */
    {28,  8,  8,  8,  8,  8, 28,  0,  0},  /* I */
    { 7,  2,  2,  2,  2, 18, 12,  0,  0},  /* J */
    {17, 18, 20, 24, 20, 18, 17,  0,  0},  /* K */
    {16, 16, 16, 16, 16, 16, 31,  0,  0},  /* L */
    {17, 27, 21, 21, 17, 17, 17,  0,  0},  /* M */
    {17, 17, 25, 21, 19, 17, 17,  0,  0},  /* N */
    {14, 17, 17, 17, 17, 17, 14,  0,  0},  /* O */
    {30, 17, 17, 30, 16, 16, 16,  0,  0},  /* P */
    {14, 17, 17, 17, 21, 18, 13,  0,  0},  /* Q */
    {30, 17, 17, 30, 20, 18, 17,  0,  0},  /* R */
    {15, 16, 16, 14,  1,  1, 30,  0,  0},  /* S */
    {31,  4,  4,  4,  4,  4,  4,  0,  0},  /* T */
    {17, 17, 17, 17, 17, 17, 14,  0,  0},  /* U */
    {17, 17, 17, 17, 17, 10,  4,  0,  0},  /* V */
    {17, 17, 17, 21, 21, 21, 10,  0,  0},  /* W */
    {17, 17, 10,  4, 10, 17, 17,  0,  0},  /* X */
    {17, 17, 10,  4,  4,  4,  4,  0,  0},  /* Y */
    {31,  1,  2,  4,  8, 16, 31,  0,  0},  /* Z */
    {28, 16, 16, 16, 16, 16, 28,  0,  0},  /* [ */
    {16, 16,  8,  4,  2,  1,  1,  0,  0},  /* backslash */
    {28,  4,  4,  4,  4,  4, 28,  0,  0},  /* ] */
    { 4, 10, 17,  0,  0,  0,  0,  0,  0},  /* ^ */
    { 0,  0,  0,  0,  0,  0,  0, 31,  0},  /* _ */
    {16,  8,  0,  0,  0,  0,  0,  0,  0},  /* ` */
    { 0,  0, 14,  1, 15, 17, 15,  0,  0},  /* a */
    {16, 16, 30, 17, 17, 17, 30,  0,  0},  /* b */
    { 0,  0, 14, 16, 16, 16, 14,  0,  0},  /* c */
    { 1,  1, 15, 17, 17, 17, 15,  0,  0},  /* d */
    { 0,  0, 14, 17, 31, 16, 14,  0,  0},  /* e */
    { 6,  8, 30,  8,  8,  8,  8,  0,  0},  /* f */
    { 0,  0, 15, 17, 17, 17, 15,  1, 14},  /* g */
    {16, 16, 30, 17, 17, 17, 17,  0,  0},  /* h */
    {16,  0, 16, 16, 16, 16, 16,  0,  0},  /* i */
    { 4,  0,  4,  4,  4,  4,  4,  4, 24},  /* j */
    {16, 16, 18, 20, 24, 20, 18,  0,  0},  /* k */
    {16, 16, 16, 16, 16, 16,  8,  0,  0},  /* l */
    { 0,  0, 26, 21, 21, 21, 21,  0,  0},  /* m */
    { 0,  0, 30, 17, 17, 17, 17,  0,  0},  /* n */
    { 0,  0, 14, 17, 17, 17, 14,  0,  0},  /* o */
    { 0,  0, 30, 17, 17, 17, 30, 16, 16},  /* p */
    { 0,  0, 15, 17, 17, 17, 15,  1,  1},  /* q */
    { 0,  0, 22, 24, 16, 16, 16,  0,  0},  /* r */
    { 0,  0, 15, 16, 14,  1, 30,  0,  0},  /* s */
    { 8,  8, 30,  8,  8,  8,  6,  0,  0},  /* t */
    { 0,  0, 17, 17, 17, 17, 15,  0,  0},  /* u */
    { 0,  0, 17, 17, 17, 10,  4,  0,  0},  /* v */
    { 0,  0, 17, 21, 21, 21, 10,  0,  0},  /* w */
    { 0,  0, 17, 10,  4, 10, 17,  0,  0},  /* x */
    { 0,  0, 17, 17, 17, 17, 15,  1, 14},  /* y */
    { 0,  0, 31,  2,  4,  8, 31,  0,  0},  /* z */
    { 4,  8,  8, 16,  8,  8,  4,  0,  0},  /* { */
    {16, 16, 16, 16, 16, 16, 16,  0,  0},  /* | */
    {16,  8,  8,  4,  8,  8, 16,  0,  0},  /* } */
    { 0,  0,  0,  9, 22,  0,  0,  0,  0},  /* ~ */
};

void clim_art_font(unsigned char px[CLIM_FONT_W * CLIM_FONT_H * 4], unsigned char advance[95]) {
    memset(px, 0, (size_t)CLIM_FONT_W * CLIM_FONT_H * 4);
    for (int c = 0; c < 95; c++) {
        int ox = c % 16 * CLIM_FONT_CELL_W, oy = c / 16 * CLIM_FONT_CELL_H;
        int width = 0;
        for (int y = 0; y < 9; y++) {
            for (int x = 0; x < 5; x++) {
                if (!(k_glyphs[c][y] & (16 >> x))) continue;
                if (x + 1 > width) width = x + 1;
                memset(px + (size_t)((oy + y) * CLIM_FONT_W + ox + x) * 4, 255, 4);
            }
        }
        advance[c] = (unsigned char)(width ? width + 1 : 4);
    }
}
