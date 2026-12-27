/*
 * Each material of a sprite (hair, armour, suit, skin) is a set of colours of its palette line, different from
 * character to character. A run of one material, between outlines, is shaded as a rounded form lit from the upper
 * left, and the hair gets strands and a sheen. The result is applied as a difference from the palette's own colour,
 * scaled from it, so fades and flashes carry through.
 */
#include "battler.h"
#include "m68k.h"

#include <stdlib.h>
#include <string.h>

#define RAM16(a) ((unsigned)(m68k_ram[a] << 8 | m68k_ram[(a) + 1]))

enum {
    GAME_SCREEN = 0xF600, SCREEN_BATTLE = 0x14,
    PARTY_NUM = 0xC600, PARTY_ID = 0xC608,          /* members less one; then their ids, a word each */
    OBJECTS = 0xE400, OBJ_TILE = 0x08, OBJ_X = 0x0A,/* a character's battle object: $80 apart, by id */
    CHARS = 8, PARTY = 4,
    W = 320, H = 224,
};

/* HAIR and SUIT are Rolf's blues; LOCKS and CLOTH are hair and dyed cloth of any other colour. */
enum { NONE, HAIR, ARMOR, SUIT, SKIN, LOCKS, CLOTH };

/* battle art, decompressed: ext/wintext.asm's WT_PartyArtTiles */
static const uint8_t art_tiles[CHARS] = {109, 95, 124, 93, 102, 103, 102, 93};

/* which material each colour of the character's palette line is */
#define SKINS [3] = SKIN, [4] = SKIN
static const uint8_t materials[CHARS][16] = {
    /* Rolf */ {SKINS, [14] = HAIR, [15] = HAIR, [1] = ARMOR, [5] = ARMOR, [6] = ARMOR, [10] = SUIT, [11] = SUIT},
    /* Nei  */ {SKINS, [14] = LOCKS, [15] = LOCKS},
    /* Rudo */ {SKINS, [12] = LOCKS, [13] = LOCKS, [1] = ARMOR, [5] = ARMOR, [6] = ARMOR},
    /* Amy  */ {SKINS, [8] = LOCKS, [9] = LOCKS, [1] = ARMOR, [5] = ARMOR, [10] = CLOTH, [11] = CLOTH,
                [12] = CLOTH, [13] = CLOTH},
    /* Hugh */ {SKINS, [14] = LOCKS, [15] = LOCKS, [5] = ARMOR, [6] = ARMOR, [8] = CLOTH, [9] = CLOTH,
                [10] = CLOTH, [11] = CLOTH, [12] = CLOTH, [13] = CLOTH},
    /* Anna */ {SKINS, [12] = LOCKS, [13] = LOCKS, [1] = ARMOR, [5] = ARMOR, [10] = CLOTH, [11] = CLOTH},
    /* Kain */ {SKINS, [14] = LOCKS, [15] = LOCKS, [5] = ARMOR, [6] = ARMOR, [8] = CLOTH, [9] = CLOTH,
                [10] = CLOTH, [11] = CLOTH, [12] = CLOTH, [13] = CLOTH},
    /* Shir */ {SKINS, [8] = LOCKS, [9] = LOCKS, [1] = ARMOR, [5] = ARMOR, [10] = CLOTH, [11] = CLOTH,
                [12] = CLOTH, [13] = CLOTH},
};

/* Where a character's hair colours are also on the suit or belt: hair reaches this many rows below the top of the
 * head, and this far to either side of its middle. Below or beyond that it is cloth. 0: they are only hair. */
static const struct { uint8_t down, side; } hair_reach[CHARS] = {
    [1] = {29, 8}, [2] = {16, 12}, [5] = {33, 14},
};

typedef struct {
    int id, base;
    int top, mid;               /* the head in this frame: its highest row, and the column down its middle */
} Member;

static Member party[PARTY];
static int members;
static uint8_t code[H][W];      /* a member's sprite pixel: its palette index (line << 4 | colour), 0 = none */
static uint8_t who[H][W];       /* and whose it is, an index into party[] */
static uint8_t seen[H][W];      /* 1: it is what the screen shows */
static int enabled, active;

void clim_battler_set(int on) { enabled = on; }

void clim_battler_frame(void) {
    members = 0;
    if (enabled && m68k_ram[GAME_SCREEN] == SCREEN_BATTLE && vdp_width() == W) {
        int n = (int)(RAM16(PARTY_NUM) & 3) + 1;
        for (int i = 0; i < n; i++) {
            unsigned id = RAM16(PARTY_ID + 2 * i), o = OBJECTS + id * 0x80;
            if (id >= CHARS || !RAM16(o)) continue;
            party[members++] = (Member){(int)id, (int)(RAM16(o + OBJ_TILE) & 0x7FF), 0, (int)RAM16(o + OBJ_X) - 128};
        }
    }
    active = members > 0;
    vdp_sprite_want_tiles = active;
    if (active) memset(code, 0, sizeof code);
}

void clim_battler_line(const VdpLine *l, int y) {
    if (!active || y >= H) return;
    for (int x = 0; x < W; x++) {
        uint8_t s = l->sprite[x], shown, under;
        if (!s) continue;
        for (int i = 0; i < members; i++) {
            if ((unsigned)(l->sprite_tile[x] - party[i].base) >= art_tiles[party[i].id]) continue;
            vdp_line_codes(l, x, &shown, &under);
            code[y][x] = s;
            who[y][x] = (uint8_t)i;
            seen[y][x] = shown == s;
            break;
        }
    }
}

static int material(int x, int y) {
    const Member *p = &party[who[y][x]];
    int m = materials[p->id][code[y][x] & 15];
    if (m == LOCKS && hair_reach[p->id].down &&
        (y - p->top >= hair_reach[p->id].down || abs(x - p->mid) > hair_reach[p->id].side))
        return CLOTH;
    return m;
}

/* Find each head from its hair's pixels, so it is followed through every pose. */
static void find_heads(void) {
    for (int i = 0; i < members; i++) {
        Member *p = &party[i];
        int top = -1, sum = 0, n = 0;
        for (int y = 0; y < H && (top < 0 || y < top + 6); y++)
            for (int x = 0; x < W; x++) {
                if (!code[y][x] || who[y][x] != i) continue;
                int m = materials[p->id][code[y][x] & 15];
                if (m != HAIR && m != LOCKS) continue;
                if (top < 0) top = y;
                sum += x;
                n++;
            }
        if (!n) continue;
        p->top = top;
        if (p->id) p->mid = (sum + n / 2) / n;   /* Rolf's stays with his object, as approved */
    }
}

/* how far the material runs from (x, y) in a direction, up to `max` */
static int run(int x, int y, int dx, int dy, int m, int max) {
    int n = 0, me = who[y][x];
    while (n < max) {
        x += dx; y += dy;
        if (x < 0 || x >= W || y < 0 || y >= H || !code[y][x] || who[y][x] != me || material(x, y) != m) break;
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
    /* above 256, how far toward white and not a multiple */
    [LOCKS] = {{132,112,166}, {174,154,200}, {216,206,230}, {256,256,256}, {292,288,276}, {332,324,300}, {386,372,336}},
    [CLOTH] = {{140,124,170}, {180,164,202}, {220,210,232}, {256,256,256}, {278,276,268}, {304,300,286}, {336,328,308}},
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
    if (m == HAIR || m == LOCKS) {
        int sx = x - party[who[y][x]].mid;
        int lean = (sx * sx) / 24;                            /* strands fall and curve around the head */
        static const int8_t strand[8] = {1, 0, -1, 0, 1, -1, 0, -1};
        step += strand[(unsigned)(sx + (y + lean) / 7) & 7];
        int top = y - u, height = u + d + 1;
        if (height > 5 && abs((y - top) * 8 / height - 2) == 0 && abs(sx) < 6) step++;   /* the sheen */
    }
    return clamp(step, -3, 3);
}

void clim_battler_draw(uint32_t *px, int pitch) {
    if (!active) return;
    find_heads();
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            unsigned c = code[y][x];
            if (!c || !seen[y][x]) continue;
            int m = material(x, y);
            if (m == NONE) continue;
            const int16_t *k = ramps[m][light(x, y, m) + 3];
            uint32_t own = vdp_color((int)(c & 63)), *p = &px[y * pitch + x], out = 0xFF000000u;
            /* the brightest channel stands for white, so that a fade takes the lights down with it */
            int hi = (int)(own & 255);
            if ((int)(own >> 8 & 255) > hi) hi = (int)(own >> 8 & 255);
            if ((int)(own >> 16 & 255) > hi) hi = (int)(own >> 16 & 255);
            for (int i = 0; i < 3; i++) {                     /* red, green, blue */
                int shift = 16 - 8 * i, o = (int)(own >> shift & 255), f = k[i] - 256;
                int lit = (m == LOCKS || m == CLOTH) && f > 0 ? o + o * f / 512 + (hi - o) * f / 256 : o * k[i] / 256;
                int v = (int)(*p >> shift & 255) + clamp(lit, 0, 255) - o;
                out |= (uint32_t)clamp(v, 0, 255) << shift;
            }
            *p = out;
        }
}
