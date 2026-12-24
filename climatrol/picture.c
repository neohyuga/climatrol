/*
 * The enemy's record in EnemyData holds its 15 colours, its art (the game's own compression) and its frames'
 * tile maps; the first frame is the one it stands in, for all but the two families below. The field's four palettes and much of VRAM are taken
 * while the Bestiary is up, so the port draws the picture itself instead of loading it.
 */
#include "picture.h"

#include "bestiary.h"
#include "desc.h"
#include "m68k.h"

enum {
    ENEMIES = 126,                  /* the records EnemyData has */
    RECORD = 64, ART_AT = 30, MAP_AT = 58,
    TILES_MAX = 512,
    MOTHER_BRAIN = 126, BODY_STEP = 28,
    GAME_SCREEN = 0xF600, SCREEN_LEVEL = 0x0C, WINDOW_COUNT = 0xDE04,
    CENTRE_X = 152,                 /* over the list, leaving the details in view */
};

/* ROM bytes; past the end reads as 0. */
static unsigned r8(uint32_t a) { return a < m68k_rom_size ? m68k_rom[a] : 0; }
static unsigned r16(uint32_t a) { return r8(a) << 8 | r8(a + 1); }
static uint32_t r32(uint32_t a) { return (uint32_t)r16(a) << 16 | r16(a + 2); }

/* DecompressArt2: blocks of 32 bytes. A count of fills (a byte and a mask of the places it goes), then the
 * bytes for the places left; a count with the top bit ends it. Returns the tiles written. */
static int decompress(uint32_t a, uint8_t *out) {
    int tiles = 0;
    while (tiles < TILES_MAX) {
        unsigned n = r8(a++);
        if (n & 0x80) break;
        uint8_t *block = out + tiles * 32;
        uint32_t filled = 0;
        while (n--) {
            uint8_t v = (uint8_t)r8(a++);
            uint32_t mask = r32(a);
            a += 4;
            for (int i = 0; i < 32; i++)
                if (mask & (0x80000000u >> i)) block[i] = v;
            filled |= mask;
        }
        for (int i = 0; i < 32; i++)
            if (!(filled & (0x80000000u >> i))) block[i] = (uint8_t)r8(a++);
        tiles++;
    }
    return tiles;
}

static uint32_t colour(unsigned c) {
    uint32_t r = (c >> 1 & 7) * 255 / 7, g = (c >> 5 & 7) * 255 / 7, b = (c >> 9 & 7) * 255 / 7;
    return 0xFF000000u | r << 16 | g << 8 | b;
}

/* The colour word for art pixel c (1-15). Mother Brain's record is all black: the battle fades her in and
 * cycles her colours, so take a gold step of the body's cycle (1-6) and the water's first (8-15). */
static unsigned word_for(int id, uint32_t rec, unsigned c) {
    if (id == MOTHER_BRAIN) {
        if (c <= 6) return r16(clim_brain_body_at + BODY_STEP + (c - 1) * 2);
        if (c >= 8) return r16(clim_brain_water_at + (c - 8) * 2);
    }
    return r16(rec + (c - 1) * 2);
}

/* The frame that shows the enemy whole. The Darksides fade in from nothing and the Firefalls rise from the
 * floor, so their first frames are not them yet. */
static unsigned frame_for(int id) {
    if (id >= 109 && id <= 111) return 5;       /* Darkside, sword drawn */
    if (id >= 118 && id <= 120) return 11;      /* Firefall, formed */
    return 0;
}

void clim_picture_draw(uint32_t *px, int stride, int w, int h) {
    static uint8_t art[TILES_MAX * 32];
    int id = clim_bestiary_picture();
    if (w != 320 || id < 1 || id > ENEMIES || m68k_ram[GAME_SCREEN] != SCREEN_LEVEL) return;
    if (!(m68k_ram[WINDOW_COUNT + 1] & 15)) return;     /* the Bestiary's windows are gone */

    uint32_t rec = clim_enemy_data_at + (uint32_t)(id - 1) * RECORD;
    uint32_t maps = r32(rec + MAP_AT);
    uint32_t frame = maps + r16(maps + frame_for(id) * 2);   /* x, y offsets, width - 1, height - 1, the cells */
    int cols = (int)r8(frame + 4) + 1, rows = (int)r8(frame + 5) + 1;
    if (cols > 40 || rows > 24) return;
    int tiles = decompress(r32(rec + ART_AT), art);

    /* A cell of border and paper around it; the two last bosses fill the screen's width and get none. */
    int box_cols = cols + 2 > w / 8 ? w / 8 : cols + 2, box_rows = rows + 2;
    int centre = box_cols * 8 > 112 ? w / 2 : CENTRE_X;
    int x0 = centre - box_cols * 4, y0 = (h - box_rows * 8) / 2;
    if (y0 < 0) return;
    clim_desc_box(px, stride, x0, y0, box_cols, box_rows);
    int left = x0 + (box_cols - cols) * 4, top = y0 + 8;

    for (int cy = 0; cy < rows; cy++)
        for (int cx = 0; cx < cols; cx++) {
            unsigned cell = r16(frame + 6 + 2u * (unsigned)(cy * cols + cx));
            int t = (int)(cell & 0x7FF) - 1;            /* the art starts at tile 1; 0 is blank */
            if (t < 0 || t >= tiles) continue;
            for (int y = 0; y < 8; y++) {
                const uint8_t *line = &art[t * 32 + (cell & 0x1000 ? 7 - y : y) * 4];
                for (int x = 0; x < 8; x++) {
                    int sx = cell & 0x800 ? 7 - x : x;
                    unsigned c = sx & 1 ? line[sx / 2] & 15u : line[sx / 2] >> 4;
                    if (c) px[(top + cy * 8 + y) * stride + left + cx * 8 + x] = colour(word_for(id, rec, c));
                }
            }
        }
}
