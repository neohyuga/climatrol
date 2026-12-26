#include "launcher_art.h"

#include <math.h>
#include <stddef.h>
#include <string.h>
#include <stdint.h>

typedef struct {
    float r, g, b;
} Rgb;

static Rgb hex(int v) { return (Rgb){(float)(v >> 16 & 255), (float)(v >> 8 & 255), (float)(v & 255)}; }

static float clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }

static float smooth(float a, float b, float v) {
    float t = clamp01((v - a) / (b - a));
    return t * t * (3.f - 2.f * t);
}

static Rgb mix(Rgb a, Rgb b, float t) {
    return (Rgb){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

/* b's light laid over a */
static Rgb add(Rgb a, Rgb b, float t) { return (Rgb){a.r + b.r * t, a.g + b.g * t, a.b + b.b * t}; }

/* The colour at t (0..1) along n evenly spaced colours. */
static Rgb ramp(const int *s, int n, float t) {
    t = clamp01(t) * (float)(n - 1);
    int i = (int)t;
    if (i > n - 2) i = n - 2;
    return mix(hex(s[i]), hex(s[i + 1]), t - (float)i);
}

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
    for (int i = 0; i < 5; i++) {
        v += value_noise(x, y) * amp;
        x *= 2.03f;
        y *= 2.03f;
        amp *= 0.5f;
    }
    return v;
}

/* A lit sphere with a glow round it. x, y, r in units of the picture's height; the light comes from the lower left. */
static Rgb planet(Rgb under, float x, float y, float cx, float cy, float r, float px, const int *tones, int ntones,
                  Rgb air, int seed, float bands) {
    float dx = (x - cx) / r, dy = (y - cy) / r;
    float d = sqrtf(dx * dx + dy * dy);
    if (d > 1.9f) return under;
    Rgb c = add(under, air, 0.45f * powf(1.f - smooth(1.f, 1.9f, d), 2.f) * smooth(0.9f, 1.f, d));
    float edge = clamp01((1.f - d) * r / px + 0.5f);
    if (edge <= 0.f) return c;
    float nz = sqrtf(clamp01(1.f - d * d));
    float light = clamp01(-0.62f * dx + 0.48f * dy + 0.62f * nz);
    float land = fbm(dx * 2.6f + (float)seed + dy * 0.6f, dy * bands + (float)seed);
    Rgb s = ramp(tones, ntones, smooth(0.f, 1.f, light));
    s = mix(s, mix(s, hex(0xfff6ee), 0.55f), smooth(0.47f, 0.66f, land) * light);
    s = mix(s, mix(s, hex(0x14103c), 0.45f), smooth(0.48f, 0.34f, land));
    s = mix(s, air, 0.7f * powf(1.f - nz, 2.2f) * (0.35f + light));
    return mix(c, s, edge);
}

static float ridge(float x, float base, float amp, float freq, float shift) {
    return base - amp * (0.6f * sinf(x * 5.1f * freq + 0.7f + shift) + 0.4f * sinf(x * 11.7f * freq + 1.2f)) -
           amp * fbm(x * 14.f * freq, shift);
}

/* The evening sky, from the top of the picture to the horizon. */
static Rgb sky(float y) {
    static const int tone[] = {0x04041a, 0x0a0c34, 0x151a5c, 0x2b2478, 0x56308a, 0x93428c, 0xd86a78, 0xffa872};
    static const float at[] = {0.f, 0.16f, 0.32f, 0.46f, 0.56f, 0.64f, 0.71f, 0.76f};
    int i = 0;
    while (i < 6 && y > at[i + 1]) i++;
    return mix(hex(tone[i]), hex(tone[i + 1]), clamp01((y - at[i]) / (at[i + 1] - at[i])));
}

/* The scene without stars; *open is set where the sky shows. */
static Rgb scene(float x, float y, float wide, float px, float tx, int *open) {
    const float top = .34f, hz = .76f;
    Rgb c = sky(y);
    float neb = fbm(x * 2.2f + y * 1.3f, y * 4.5f - x * .8f);
    float band = expf(-powf((y - .30f + (x - wide * .5f) * .14f) / .17f, 2));
    c = mix(c, hex(0x2f7a9e), .38f * smooth(.46f, .78f, neb) * band);
    c = mix(c, hex(0x8a4aa8), .30f * smooth(.50f, .80f, fbm(x * 3.1f + 9, y * 6.f)) * band);
    *open = y < .66f;

    static const int ice[] = {0x0c1248, 0x1c3684, 0x2e66bc, 0x55a0e0, 0x9cd4fa, 0xe8faff};
    static const int grn[] = {0x08202a, 0x0e4a3c, 0x23844a, 0x62bc4e, 0xbce870, 0xf4ffc0};
    /* narrow screens: the big planet moves aside, clear of the tower's beacon */
    float m1x = wide - .22f + .095f * (1.f - smooth(1.35f, 1.65f, wide)), m2x = tx - .34f;
    c = planet(c, x, y, m1x, .18f, .125f, px, ice, 6, hex(0x5aa8ff), 3, 5.f);
    c = planet(c, x, y, m2x, .11f, .042f, px, grn, 6, hex(0x40d890), 11, 4.f);
    if (hypotf(x - m1x, y - .18f) < .126f || hypotf(x - m2x, y - .11f) < .043f) *open = 0;

    /* two ranges: the far one takes the colour of the haze, the near one is darker, both rim lit */
    float r1 = ridge(x, .735f, .042f, 1.f, 0.f);
    if (y > r1) {
        c = mix(hex(0x8c4684), hex(0x4a2a72), clamp01((y - r1) / .05f));
        if (y - r1 < px * 1.1f) c = hex(0xe88a90);
        *open = 0;
    }
    float r2 = ridge(x, .762f, .022f, 1.7f, 2.4f);
    if (y > r2) {
        c = mix(hex(0x341a5c), hex(0x1c1048), clamp01((y - r2) / .03f));
        if (y - r2 < px * 1.1f) c = hex(0x7a3c86);
        *open = 0;
    }

    if (y > hz) {
        float depth = y - hz, above = depth - px;
        int line = above <= 0 || (int)(.55f / (depth + .03f)) != (int)(.55f / (above + .03f));
        float k = 1.f / ((depth + .035f) * .55f);
        float here = (x - wide * .5f) * k, left = (x - px - wide * .5f) * k;
        if (floorf(here) != floorf(left)) line = 1;
        static const int ground[] = {0x3a1c6e, 0x1a1258, 0x0c0a38, 0x05051c};
        static const int wire[] = {0xc060d8, 0x6a54e0, 0x2c58d0, 0x14309a};
        float t = clamp01(depth / .24f);
        c = ramp(ground, 4, t);
        /* the tower and the horizon mirrored in the floor */
        c = add(c, hex(0x20c8d8), .28f * expf(-fabsf(x - tx) * 22) * (1 - t));
        c = add(c, hex(0xc05a60), .30f * expf(-depth * 30));
        if (line) c = mix(ramp(wire, 4, t), hex(0x50f0ff), .7f * expf(-fabsf(x - tx) * 7) * (1 - t * .6f));
        c = mix(c, hex(0x05051c), .55f * smooth(.84f, .93f, y));
        if (depth < px * 1.5f) c = mix(hex(0xffc8a0), hex(0xfff0d8), expf(-fabsf(x - tx) * 4));
        *open = 0;
    }

    float dx = x - tx, dy = y - top;
    c = add(c, hex(0x38e8e8), .62f * expf(-hypotf(dx, dy) * 13));
    c = add(c, hex(0x1850a0), .25f * expf(-hypotf(dx, dy) * 5));
    if (y > top && y < .82f) {
        float t = (y - top) / (.82f - top), half = .008f + .040f * t * t;
        if ((t > .26f && t < .30f) || (t > .60f && t < .64f)) half += .016f;
        if (t > .94f) half += .030f;
        if (fabsf(dx) <= half) {
            float u = dx / half; /* a round shaft: lit from the left, a warm bounce on the right */
            static const int shaft[] = {0x8cf4f0, 0x2cb4c8, 0x146c98, 0x103e72, 0x10245a, 0x402868, 0x7a4478};
            c = ramp(shaft, 7, (u + 1) * .5f);
            c = mix(c, hex(0x0c1040), smooth(.55f, 1.f, t) * .35f);
            if ((t > .26f && t < .30f) || (t > .60f && t < .64f)) c = mix(c, hex(0xd8ffff), y - (top + (t > .5f ? .60f : .26f) * .48f) < px * 1.2f ? .7f : 0.f);
            float wx = fabsf(dx) - half * .45f;
            int row = (int)(y / .034f);
            if (fabsf(wx) < px * .7f && fmodf(y, .034f) < px * 2 && t > .10f && t < .92f && hash2(row, dx < 0) > .45f)
                c = hash2(row, 7) > .5f ? hex(0xffe870) : hex(0xffae48);
            *open = 0;
        }
    }
    if (y > top - .085f && y <= top && fabsf(dx) < px * .6f) c = hex(0xc8ffff);
    float bd = hypotf(dx, y - (top - .092f));
    c = add(c, hex(0xffc860), .8f * expf(-bd * 60));
    if (bd < .012f) c = mix(hex(0xffffff), hex(0xffd060), bd / .012f);
    for (int i = 0; i < 3; i++) {
        float rx = .085f + .075f * i, ry = rx * .24f;
        float ex = dx / rx, ey = (y - (top + .012f * i)) / ry, d = hypotf(ex, ey);
        if (d < .5f || d > 1.5f) continue;
        float grad = sqrtf(ex * ex / (rx * rx) + ey * ey / (ry * ry)) / d;
        if (ey < 0 && fabsf(dx) < .012f && y > top) continue;
        float off = fabsf(d - 1) / grad / px;
        Rgb ring = ey > 0 ? mix(hex(0xc8fff8), hex(0x40b0f0), fabsf(ex)) : mix(hex(0x3890c0), hex(0x5850b0), fabsf(ex));
        if (off < .55f) c = ring;
        else if (off < 1.9f) c = mix(c, ring, .22f);
    }
    return c;
}

/* Full colour; a dither of one step keeps the long gradients from banding when the pixels are enlarged. */
static unsigned char level(float v, int x, int y) {
    static const unsigned char bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    float q = floorf((v < 0.f ? 0.f : v > 255.f ? 255.f : v) + ((float)bayer[y & 3][x & 3] + 0.5f) / 16.f);
    return (unsigned char)(q > 255.f ? 255.f : q);
}

static void put(unsigned char *p, Rgb c, int x, int y) {
    p[0] = level(c.r, x, y);
    p[1] = level(c.g, x, y);
    p[2] = level(c.b, x, y);
    p[3] = 255;
}

void clim_art_background(unsigned char *out, int w, int h) {
    if (!out || w < 1 || h < 1) return;
    const float px = 1.f / (float)h;
    const float wide = (float)w / (float)h;
    const float tx = wide > 1.2f ? wide * 0.80f : wide * 0.72f;    /* the tower */
    for (int iy = 0; iy < h; iy++) {
        float y = ((float)iy + 0.5f) * px;
        for (int ix = 0; ix < w; ix++) {
            float x = ((float)ix + 0.5f) * px;
            int open;
            Rgb c = scene(x, y, wide, px, tx, &open);
            /* stars only where the sky shows */
            float pick = hash2(ix, iy);
            if (open && y < 0.60f && pick > 0.9955f) {
                static const int tint[] = {0xffffff, 0xbcd8ff, 0xffe4b8, 0xd8c0ff};
                c = mix(c, hex(tint[(int)(hash2(iy, ix) * 3.99f)]), pick > 0.999f ? 1.f : 0.5f);
            }
            put(out + ((size_t)iy * (size_t)w + (size_t)ix) * 4, c, ix, iy);
        }
    }
}

void clim_art_icon(unsigned char *out, int size) {
    if (!out || size < 1) return;
    /* a square cut of a 16:9 picture, round the tower */
    const float side = 0.80f, px = side / (float)size, wide = 16.f / 9.f, tx = wide * 0.80f;
    for (int iy = 0; iy < size; iy++) {
        float y = 0.03f + ((float)iy + 0.5f) * px;
        for (int ix = 0; ix < size; ix++) {
            float x = tx - side * 0.5f + ((float)ix + 0.5f) * px;
            int open;
            Rgb c = scene(x, y, wide, px, tx, &open);
            if (open && y < 0.6f && hash2(ix, iy) > 0.994f) c = hex(0xdce8ff);
            put(out + ((size_t)iy * (size_t)size + (size_t)ix) * 4, c, ix, iy);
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

static int glyph_index(unsigned char c) { return (c < 32 || c > 126) ? '?' - 32 : c - 32; }

/* How far the pen moves after a glyph, the gap included. */
static unsigned char glyph_advance(int g) {
    int width = 0;
    for (int y = 0; y < 9; y++) {
        for (int x = 0; x < 5; x++) {
            if ((k_glyphs[g][y] & (16 >> x)) && x + 1 > width) width = x + 1;
        }
    }
    return (unsigned char)(width ? width + 1 : 4);
}

void clim_art_font(unsigned char px[CLIM_FONT_W * CLIM_FONT_H * 4], unsigned char advance[95]) {
    memset(px, 0, (size_t)CLIM_FONT_W * CLIM_FONT_H * 4);
    for (int c = 0; c < 95; c++) {
        int ox = c % 16 * CLIM_FONT_CELL_W, oy = c / 16 * CLIM_FONT_CELL_H;
        for (int y = 0; y < 9; y++) {
            for (int x = 0; x < 5; x++) {
                if (!(k_glyphs[c][y] & (16 >> x))) continue;
                memset(px + (size_t)((oy + y) * CLIM_FONT_W + ox + x) * 4, 255, 4);
            }
        }
        advance[c] = glyph_advance(c);
    }
}

/* Is pixel (x, y) of the string set, in font pixels? */
static int ink(const char *s, int x, int y) {
    unsigned char advance;
    if (x < 0 || y < 0 || y >= 9) return 0;
    for (; *s; s++) {
        int g = glyph_index((unsigned char)*s);
        advance = glyph_advance(g);
        if (x < advance) return x < 5 && (k_glyphs[g][y] & (16 >> x)) != 0;
        x -= advance;
    }
    return 0;
}

/* The string at three times the size, the stair steps of its diagonals smoothed (the Scale3x rule). */
static int big_ink(const char *s, int bx, int by) {
    if (bx < 0 || by < 0) return 0;
    int x = bx / 3, y = by / 3;
    int a = ink(s, x - 1, y - 1), b = ink(s, x, y - 1), c = ink(s, x + 1, y - 1);
    int d = ink(s, x - 1, y), e = ink(s, x, y), f = ink(s, x + 1, y);
    int g = ink(s, x - 1, y + 1), h = ink(s, x, y + 1), i = ink(s, x + 1, y + 1);
    if (b == h || d == f) return e;
    switch (by % 3 * 3 + bx % 3) {
    case 0: return d == b ? d : e;
    case 1: return (d == b && e != c) || (b == f && e != a) ? b : e;
    case 2: return b == f ? f : e;
    case 3: return (d == b && e != g) || (d == h && e != a) ? d : e;
    case 5: return (b == f && e != i) || (h == f && e != c) ? f : e;
    case 6: return d == h ? d : e;
    case 7: return (d == h && e != i) || (h == f && e != g) ? h : e;
    case 8: return h == f ? f : e;
    default: return e;
    }
}

void clim_art_title_size(const char *s, int *w, int *h) {
    int text = 0;
    for (; *s; s++) text += glyph_advance(glyph_index((unsigned char)*s));
    *w = text * 3 + CLIM_TITLE_PAD + 5;
    *h = 27 + CLIM_TITLE_PAD + 5;
}

void clim_art_title(const char *s, unsigned char *out) {
    static const int face[] = {0xffffff, 0xd8fffc, 0x8cecf4, 0x46b8ee, 0x6a78e8, 0xc070d8, 0xffb0a0};
    int w, h;
    clim_art_title_size(s, &w, &h);
    memset(out, 0, (size_t)w * (size_t)h * 4);
    for (int iy = 0; iy < h; iy++) {
        for (int ix = 0; ix < w; ix++) {
            int x = ix - CLIM_TITLE_PAD, y = iy - CLIM_TITLE_PAD;
            int edge = 0, shadow = 0;
            for (int b = -1; b <= 1; b++) {
                for (int a = -1; a <= 1; a++) {
                    edge |= big_ink(s, x + a, y + b);
                    shadow |= big_ink(s, x - 3 + a, y - 3 + b);
                }
            }
            unsigned char *p = out + ((size_t)iy * (size_t)w + (size_t)ix) * 4;
            if (big_ink(s, x, y))
                put(p, big_ink(s, x, y - 1) ? ramp(face, 7, (float)y / 20.f) : hex(0xffffff), ix, iy);
            else if (edge)
                put(p, hex(0x1c1250), 0, 0);
            else if (shadow)
                put(p, hex(0x02020e), 0, 0);
        }
    }
}
