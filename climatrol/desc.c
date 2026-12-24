/*
 * The description box. Which item or technique is highlighted is read from what the game has on screen: the
 * top window of its stack ($FFDF00), that window's cursor sprite (object RAM) and the runs of proportional
 * text in the window's art (WT_RUNS, the retranslation's ext/wintext.asm), whose data points at the item's
 * or technique's record. So every list is covered - field, equip, battle, shop, macros - with no hook in the
 * game. The box is the game's message window: its border and paper tiles from VRAM, its palette, its font.
 */
#include "desc.h"
#include <stddef.h>
#include "m68k.h"
#include "vdp.h"

#define RAM16(a) ((unsigned)(m68k_ram[a] << 8 | m68k_ram[(a) + 1]))
#define RAM32(a) ((uint32_t)(RAM16(a) << 16 | RAM16((a) + 2)))

enum {
    OBJECTS = 0xE000, WINDOWS = 0xDF00, WINDOW_COUNT = 0xDE04, MESSAGE_UP = 0xCD10,
    SCROLL_Y = 0xF718, SCROLL_X = 0xF71A, INPUT_WINDOW = 0xDE54,
    RUNS = 0x8C00, RUNS_N = 48,
    INFO_OFF = 0xC7E0,              /* PO_RATE: bit 4 item info off, bit 5 technique info off */
    PARTY_NUM = 0xC600, PARTY_ID = 0xC608, NAMES = 0xC660, NAME_EXT = 0xC686,
    BOX_W = 26, BOX_H = 6,          /* cells, border included */
    BOX_WIDE = 38,                  /* at the top of a battle: over both enemy name panes */
    GAME_SCREEN = 0xF600, SCREEN_BATTLE = 0x14, SCREEN_BUILDING = 0x10,
    SHOP_X = 16, SHOP_ROW = 20,     /* the shopkeeper's message window: the box takes its place */
    TEXT_END = 0xC4,
    FONT_BASE = 0x500,              /* window art byte b is tile $500 + b */
};

/* The highlighted record, and the top window's cells on screen. NULL: no description. */
static const ClimDesc *find(int *win_row, int *win_rows) {
    unsigned n = RAM16(WINDOW_COUNT) & 15;
    if (!n) return NULL;
    unsigned obj = OBJECTS + (n - 1) * 0x40, win = WINDOWS + (n - 1) * 16;
    if (!RAM16(obj)) return NULL;                                /* a window with no cursor */
    /* In a shop the box stands where the shopkeeper speaks: gone once the list gives up the input. */
    if (m68k_ram[GAME_SCREEN] == SCREEN_BUILDING && !RAM16(INPUT_WINDOW)) return NULL;
    int cx = (int)RAM16(obj + 0xA) - 128, cy = (int)RAM16(obj + 0xE) - 128;
    if (cx < 0 || cy < 0 || cx >= 320 || cy >= 240) return NULL;  /* hidden */
    cx /= 8;
    cy /= 8;
    uint32_t art = RAM32(win + 6);
    if ((art & 0xFF0000) != 0xFF0000) return NULL;
    int stride = (int)RAM16(win + 10) - 1, rows = (int)RAM16(win + 12) + 1;
    if (stride <= 0 || stride > 64 || rows > 32) return NULL;
    unsigned addr = RAM16(win);
    int col0 = (int)((((addr & 0x7F) - ((RAM16(SCROLL_X) & 0x1F8) >> 2)) & 0x7F) / 2);
    int row0 = (int)((((addr - ((RAM16(SCROLL_Y) & 0xF8) << 4)) & 0x0F80)) >> 7);
    *win_row = row0;
    *win_rows = rows + 1;
    for (int i = 0; i < RUNS_N; i++) {
        unsigned run = RUNS + (unsigned)i * 8;
        unsigned at = RAM16(run);
        if (!at) continue;
        unsigned off = (at - (art & 0xFFFF)) & 0xFFFF;
        if (off >= (unsigned)(stride * rows)) continue;
        int row = row0 + (int)off / stride, col = col0 + (int)off % stride + 1;
        if ((row & 31) != cy || col < cx || col > cx + 3) continue;
        uint32_t data = RAM32(run + 4);
        uint32_t item = data - clim_desc_items_at, tech = data - clim_desc_techs_at;
        unsigned off_bits = m68k_ram[INFO_OFF];
        if (item < 128 * 16 && !(item % 16)) return off_bits & 0x10 ? NULL : &clim_item_desc[item / 16];
        if (tech < 64 * 8 && !(tech % 8)) return off_bits & 0x20 ? NULL : &clim_tech_desc[tech / 8];
    }
    return NULL;
}

static void draw_tile(uint32_t *px, int stride, int x, int y, unsigned tile) {
    const uint8_t *t = &vdp.vram[(tile * 32) & 0xFFFF];
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++) {
            int c = i & 1 ? t[j * 4 + i / 2] & 15 : t[j * 4 + i / 2] >> 4;
            if (c) px[(y + j) * stride + x + i] = vdp_color(c);
        }
}

/* One letter at x; returns where the next one starts. */
static int draw_glyph(uint32_t *px, int stride, int x, int y, int end, uint8_t c, uint32_t ink) {
    int adv = m68k_rom[clim_desc_width_at + c];
    if (x + adv > end) return end;
    for (int j = 0; j < 8; j++) {
        unsigned bits = m68k_rom[clim_desc_font_at + c * 8u + (unsigned)j];
        for (int i = 0; i < 8; i++)
            if (bits & (0x80u >> i)) px[(y + j) * stride + x + i] = ink;
    }
    return x + adv;
}

static int draw_text(uint32_t *px, int stride, int x, int y, int end, const char *s, uint32_t ink) {
    for (; (uint8_t)*s != TEXT_END; s++) x = draw_glyph(px, stride, x, y, end, (uint8_t)*s, ink);
    return x;
}

/* "ROLF, NEI can wear it." for the party members whose bit is set in `who`. */
static void draw_wearers(uint32_t *px, int stride, int x, int y, int end, unsigned who, uint32_t ink) {
    int any = 0, count = (int)RAM16(PARTY_NUM);
    for (int m = 0; m <= count && m < 4; m++) {
        unsigned id = RAM16(PARTY_ID + (unsigned)m * 2) & 7;
        if (!(who >> id & 1)) continue;
        if (any++) x = draw_text(px, stride, x, y, end, clim_desc_comma, ink);
        for (int i = 0; i < 6; i++) {
            uint8_t c = m68k_ram[i < 4 ? NAMES + id * 4 + (unsigned)i : NAME_EXT + id * 2 + (unsigned)i - 4];
            if (c == TEXT_END || (i >= 4 && !c)) break;
            x = draw_glyph(px, stride, x, y, end, c, ink);
        }
    }
    if (any) draw_text(px, stride, x, y, end, clim_desc_can_wear, ink);
}

int clim_desc_text_width(const char *s) {
    int width = 0;
    for (; (uint8_t)*s != TEXT_END; s++) width += m68k_rom[clim_desc_width_at + (uint8_t)*s];
    return width;
}

void clim_desc_text(uint32_t *px, int stride, int x, int y, const char *s) {
    draw_text(px, stride, x, y, x + clim_desc_text_width(s), s, vdp_color(1));
}

void clim_desc_box(uint32_t *px, int stride, int x, int y, int cols, int rows) {
    for (int j = 0; j < rows; j++)
        for (int i = 0; i < cols; i++) {
            unsigned art = !j ? (!i ? 0xB8 : i == cols - 1 ? 0xBA : 0xB9)
                         : j == rows - 1 ? (!i ? 0xBD : i == cols - 1 ? 0xBF : 0xBE)
                         : !i ? 0xBB : i == cols - 1 ? 0xBC : 0x26;
            draw_tile(px, stride, x + i * 8, y + j * 8, FONT_BASE + art);
        }
}

void clim_desc_draw(uint32_t *px, int stride, int w, int h) {
    int win_row, win_rows;
    if (w != 320) return;
    const ClimDesc *d = find(&win_row, &win_rows);
    if (!d || (uint8_t)d->line[0][0] == TEXT_END) return;

    /* At the bottom, as the game's messages; at the top if that would cover the list or a message. */
    int bottom = h / 8 - BOX_H, row = bottom;
    if ((win_row + win_rows > bottom || RAM16(MESSAGE_UP)) && win_row >= BOX_H) row = 0;
    int y0 = row * 8;
    int cells = !row && m68k_ram[GAME_SCREEN] == SCREEN_BATTLE ? BOX_WIDE : BOX_W;
    int x0 = (w - cells * 8) / 2;
    if (m68k_ram[GAME_SCREEN] == SCREEN_BUILDING) {
        x0 = SHOP_X;
        y0 = SHOP_ROW * 8;
    }

    clim_desc_box(px, stride, x0, y0, cells, BOX_H);

    uint32_t ink = vdp_color(1);
    int x = x0 + 8, end = x + (cells - 2) * 8;
    draw_text(px, stride, x, y0 + 16, end, d->line[0], ink);
    if ((uint8_t)d->line[1][0] != TEXT_END) draw_text(px, stride, x, y0 + 32, end, d->line[1], ink);
    else if (d->who) draw_wearers(px, stride, x, y0 + 32, end, d->who, ink);
}
