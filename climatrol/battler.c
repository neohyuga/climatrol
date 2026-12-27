/*
 * Each material of the sprite (hair, armour, suit, skin) is a set of colours of its palette line. A run of one
 * material, between outlines, is shaded as a rounded form lit from the upper left, and the hair gets strands and
 * a sheen. The result is applied as a difference from the palette's own colour, scaled from it, so fades and
 * flashes carry through.
 */
#include "battler.h"
#include "m68k.h"

#include <stdlib.h>
#include <string.h>

#define RAM16(a) ((unsigned)(m68k_ram[a] << 8 | m68k_ram[(a) + 1]))

enum {
    GAME_SCREEN = 0xF600, SCREEN_BATTLE = 0x14,
    ROLF = 0xE400, OBJ_TILE = 0x08, OBJ_X = 0x0A,   /* his battle object */
    ART_TILES = 109,                                /* his battle art, decompressed */
    W = 320, H = 224,
};

enum { NONE, HAIR, ARMOR, SUIT, SKIN };

static uint8_t code[H][W];      /* his sprite pixel's palette index (line << 4 | colour), 0 = not his */
static uint8_t seen[H][W];      /* 1: it is what the screen shows */
static int on = -1, active, base, mid;

static int material(unsigned c) {
    switch (c & 15) {
    case 14: case 15: return HAIR;
    case 1: case 5: case 6: return ARMOR;
    case 10: case 11: return SUIT;
    case 3: case 4: return SKIN;
    default: return NONE;
    }
}

void clim_battler_frame(void) {
    if (on < 0) {
        const char *e = getenv("CLIM_ROLF_PROTOTYPE");
        on = e && e[0] == '1';
    }
    active = on && m68k_ram[GAME_SCREEN] == SCREEN_BATTLE && vdp_width() == W && RAM16(ROLF);
    vdp_sprite_want_tiles = active;
    if (!active) return;
    base = (int)(RAM16(ROLF + OBJ_TILE) & 0x7FF);
    mid = (int)RAM16(ROLF + OBJ_X) - 128;
    memset(code, 0, sizeof code);
}

void clim_battler_line(const VdpLine *l, int y) {
    if (!active || y >= H) return;
    for (int x = 0; x < W; x++) {
        uint8_t s = l->sprite[x], shown, under;
        if (!s || (unsigned)(l->sprite_tile[x] - base) >= ART_TILES) continue;
        vdp_line_codes(l, x, &shown, &under);
        code[y][x] = s;
        seen[y][x] = shown == s;
    }
}

/* how far the material runs from (x, y) in a direction, up to `max` */
static int run(int x, int y, int dx, int dy, int m, int max) {
    int n = 0;
    while (n < max) {
        x += dx; y += dy;
        if (x < 0 || x >= W || y < 0 || y >= H || !code[y][x] || material(code[y][x]) != m) break;
        n++;
    }
    return n;
}

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* The steps of light, darkest first, as parts of 256 per channel: shadows lean cool, lights warm. */
static const int16_t ramps[][7][3] = {
    [HAIR]  = {{120, 96,170}, {165,142,205}, {212,200,232}, {256,256,256}, {288,296,268}, {330,350,286}, {385,420,310}},
    [ARMOR] = {{120,128,168}, {164,174,206}, {212,220,236}, {256,256,256}, {272,270,262}, {292,286,268}, {320,312,284}},
    [SUIT]  = {{150,100,150}, {188,150,186}, {224,210,224}, {256,256,256}, {300,330,280}, {340,440,310}, {400,580,350}},
    [SKIN]  = {{170,130,150}, {200,170,184}, {230,215,220}, {256,256,256}, {272,268,258}, {288,280,264}, {300,296,272}},
};

/* light on a pixel, -3..3 */
static int light(int x, int y, int m) {
    int l = run(x, y, -1, 0, m, 12), r = run(x, y, 1, 0, m, 12);
    int u = run(x, y, 0, -1, m, 12), d = run(x, y, 0, 1, m, 12);
    /* -256 on the lit side of the run, +256 on the far side */
    int across = (l - r) * 256 / (l + r + 1), down = (u - d) * 256 / (u + d + 1);
    int v = -(across * 5 + down * 4) / 9;                     /* + is lit */
    int step = (v * 3 + (v < 0 ? -96 : 96)) / 192;
    if (!d && u > 1) step--;                                  /* the underside */
    if (!l && !u && r + d > 2) step++;                        /* the edge toward the light */
    if (m == HAIR) {
        int sx = x - mid, lean = (sx * sx) / 24;              /* strands fall and curve around the head */
        static const int8_t strand[8] = {1, 0, -1, 0, 1, -1, 0, -1};
        step += strand[(unsigned)(sx + (y + lean) / 7) & 7];
        int top = y - u, height = u + d + 1;
        if (height > 5 && abs((y - top) * 8 / height - 2) == 0 && abs(sx) < 6) step++;   /* the sheen */
    }
    return clamp(step, -3, 3);
}

void clim_battler_draw(uint32_t *px, int pitch) {
    if (!active) return;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            unsigned c = code[y][x];
            if (!c || !seen[y][x]) continue;
            int m = material(c);
            if (m == NONE) continue;
            const int16_t *k = ramps[m][light(x, y, m) + 3];
            uint32_t own = vdp_color((int)(c & 63)), *p = &px[y * pitch + x], out = 0xFF000000u;
            for (int i = 0; i < 3; i++) {                     /* red, green, blue */
                int shift = 16 - 8 * i, o = (int)(own >> shift & 255);
                int v = (int)(*p >> shift & 255) + clamp(o * k[i] / 256, 0, 255) - o;
                out |= (uint32_t)clamp(v, 0, 255) << shift;
            }
            *p = out;
        }
}
