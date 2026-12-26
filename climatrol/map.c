#include "map.h"
#include "musicscreen.h"
#include "statscreen.h"

#include "bus.h"
#include "desc.h"
#include "m68k.h"
#include "mapdata.h"
#include "places.h"
#include "userdir.h"

#include <stdio.h>
#include <string.h>

#define RAM16(a) ((unsigned)(m68k_ram[a] << 8 | m68k_ram[(a) + 1]))

enum {
    GAME_SCREEN = 0xF600, SCREEN_LEVEL = 0x0C,
    DEMO_FLAG = 0xF750,
    LEVEL_INDEX = 0xC640,
    LEADER_X = 0xE40A, LEADER_Y = 0xE40E,      /* the leading character's object */
    TEXT_END = 0xC4,
    TOP = 24, BOTTOM = 24, LEGEND = 128,       /* the frame around the map, px */
};

enum { CLOSED, OPEN, CLOSING };

static struct {
    int state, device;
    uint8_t prev;
    int floor, here;                            /* the floor shown; the party's */
    int px, py;                                 /* the party's cell */
    int zoomed;
    float cx, cy;                               /* the cell at the middle of a zoomed view */
    unsigned ticks;
    ClimDungeon dungeon;                        /* no floors: not in a dungeon */
    int reveal;                                 /* tell what unopened chests hold */
} map;

static char reveal_path[4096];

void clim_map_bind(const char *sram_path) {
    map.reveal = 0;
    reveal_path[0] = 0;
    if (!sram_path || !sram_path[0]) return;
    if ((size_t)snprintf(reveal_path, sizeof reveal_path, "%s.map", sram_path) >= sizeof reveal_path) {
        reveal_path[0] = 0;
        return;
    }
    FILE *f = fopen(reveal_path, "rb");
    if (!f) return;
    map.reveal = fgetc(f) == '1';
    fclose(f);
}

static void reveal_toggle(void) {
    map.reveal = !map.reveal;
    if (reveal_path[0]) clim_write_atomic(reveal_path, map.reveal ? "1" : "0", 1);
}

int clim_map_available(void) {
    return m68k_rom && m68k_ram[GAME_SCREEN] == SCREEN_LEVEL && !RAM16(DEMO_FLAG);
}

int clim_map_here(void) { return clim_map_available() && clim_map_is_dungeon(RAM16(LEVEL_INDEX)); }
int clim_map_shown(void) { return map.state == OPEN; }
int clim_map_holding(void) { return map.state != CLOSED; }
void clim_map_hints(int device) { map.device = device; }

void clim_map_reset(void) {
    clim_map_free(&map.dungeon);
    map.state = CLOSED;
}

void clim_map_open(void) {
    if (map.state != CLOSED || !clim_map_available()) return;
    unsigned level = RAM16(LEVEL_INDEX);
    map.state = OPEN;
    map.prev = bus_pad[0];
    map.zoomed = 0;
    map.ticks = 0;
    map.floor = map.here = 0;
    map.px = (int)(RAM16(LEADER_X) >> 4);
    map.py = (int)(RAM16(LEADER_Y) >> 4);
    if (!clim_map_load(&map.dungeon, m68k_rom, m68k_rom_size, level)) return;
    for (int i = 0; i < map.dungeon.floors; i++)
        if (map.dungeon.floor[i].level == level) map.floor = map.here = i;
}

static void close_map(void) {
    if (map.state == OPEN) map.state = CLOSING;
}

void clim_map_toggle(void) {
    if (clim_statscreen_holding() || clim_musicscreen_holding()) return;
    if (map.state == OPEN) close_map();
    else clim_map_open();
}

/* The cells of a floor worth showing: what can be walked on and what is marked. */
static void bounds(const ClimFloor *f, int *x0, int *y0, int *x1, int *y1) {
    *x0 = f->w, *y0 = f->h, *x1 = -1, *y1 = -1;
    for (int y = 0; y < f->h; y++)
        for (int x = 0; x < f->w; x++) {
            if (f->cell[y * f->w + x] == CLIM_CELL_WALL) continue;
            if (x < *x0) *x0 = x;
            if (x > *x1) *x1 = x;
            if (y < *y0) *y0 = y;
            if (y > *y1) *y1 = y;
        }
    if (*x1 < 0) *x0 = *y0 = 0, *x1 = f->w - 1, *y1 = f->h - 1;
    *x0 -= 1, *y0 -= 1, *x1 += 1, *y1 += 1;
}

/* Where a zoomed view starts out: on the party, or in the middle of another floor. */
static void centre(void) {
    const ClimFloor *f = &map.dungeon.floor[map.floor];
    int x0, y0, x1, y1;
    bounds(f, &x0, &y0, &x1, &y1);
    map.cx = map.floor == map.here ? (float)map.px + 0.5f : (float)(x0 + x1 + 1) * 0.5f;
    map.cy = map.floor == map.here ? (float)map.py + 0.5f : (float)(y0 + y1 + 1) * 0.5f;
}

void clim_map_floor_step(int step) {
    if (map.state != OPEN) return;
    int to = map.floor + step;
    if (to < 0 || to >= map.dungeon.floors) return;
    map.floor = to;
    if (map.zoomed) centre();
}

void clim_map_step(uint8_t pad) {
    uint8_t pressed = (uint8_t)(pad & ~map.prev);
    map.prev = pad;
    map.ticks++;
    if (map.state == CLOSING) {
        /* the game must not see the press that closed the map */
        if (!pad) clim_map_reset();
        return;
    }
    /* a step under way when the map opened goes on, and can end in a battle */
    if (!clim_map_available()) {
        close_map();
        return;
    }
    map.px = (int)(RAM16(LEADER_X) >> 4);
    map.py = (int)(RAM16(LEADER_Y) >> 4);
    if (pressed & PAD_B) {
        close_map();
        return;
    }
    if (!map.dungeon.floors) {
        if (pressed & (PAD_A | PAD_C | PAD_START)) close_map();
        return;
    }
    if (pressed & PAD_A) reveal_toggle();
    if (pressed & PAD_C) {
        map.zoomed = !map.zoomed;
        if (map.zoomed) centre();
    }
    if (!map.zoomed) return;
    int x0, y0, x1, y1;
    bounds(&map.dungeon.floor[map.floor], &x0, &y0, &x1, &y1);
    if (pad & PAD_LEFT) map.cx -= 0.5f;
    if (pad & PAD_RIGHT) map.cx += 0.5f;
    if (pad & PAD_UP) map.cy -= 0.5f;
    if (pad & PAD_DOWN) map.cy += 0.5f;
    if (map.cx < (float)x0) map.cx = (float)x0;
    if (map.cx > (float)x1) map.cx = (float)x1;
    if (map.cy < (float)y0) map.cy = (float)y0;
    if (map.cy > (float)y1) map.cy = (float)y1;
}

/* ------------------------------------------------------------- drawing */

typedef struct {
    uint32_t *px;
    int stride;
    int x0, y0, x1, y1;                         /* nothing is drawn outside */
} Canvas;

static void fill(const Canvas *c, int x, int y, int w, int h, uint32_t colour) {
    int x1 = x + w, y1 = y + h;
    if (x < c->x0) x = c->x0;
    if (y < c->y0) y = c->y0;
    if (x1 > c->x1) x1 = c->x1;
    if (y1 > c->y1) y1 = c->y1;
    for (int j = y; j < y1; j++)
        for (int i = x; i < x1; i++) c->px[j * c->stride + i] = colour;
}

#define INK     0xFF000000u
#define WHITE   0xFFFFFFFFu
#define PAPER   0xFF0A0A18u
#define FLOOR   0xFF5C6890u
#define HARM    0xFFB03030u
#define STAIRS  0xFFFFD800u
#define EXIT    0xFF30D050u
#define PIT     0xFFC060F0u
#define CHEST   0xFFFF8C10u
#define OPENED  0xFFB0B0B0u
#define DOOR    0xFF30A0FFu
#define STORY   0xFFFF4890u
#define EXAMINE 0xFF40F0E0u
#define YOU     0xFFFF2020u

/* Capitals, 3 x 5, a row of three bits each from the top. */
static const uint16_t letters[26] = {
    025755, 065656, 034443, 065556, 074647, 074644, 034553, 055755, 072227, 011152, 055655, 044447, 057755,
    065555, 025552, 065644, 025573, 065655, 034216, 072222, 055557, 055552, 055775, 055255, 055222, 071247,
};

/* A stairs mark: its pair's label on a yellow tag, centred on x, y. */
static void tag(const Canvas *c, int x, int y, const char *label, int k) {
    int n = (int)strlen(label), w = (n * 4 + 1) * k, h = 7 * k;
    x -= w / 2;
    y -= h / 2;
    fill(c, x - 1, y - 1, w + 2, h + 2, INK);
    fill(c, x, y, w, h, STAIRS);
    for (int i = 0; i < n; i++) {
        uint16_t bits = letters[label[i] - 'A'];
        for (int row = 0; row < 5; row++)
            for (int col = 0; col < 3; col++)
                if (bits >> ((4 - row) * 3 + (2 - col)) & 1)
                    fill(c, x + (1 + i * 4 + col) * k, y + (1 + row) * k, k, k, INK);
    }
}

static void diamond(const Canvas *c, int x, int y, int r, uint32_t colour) {
    for (int j = -r; j <= r; j++) {
        int half = r - (j < 0 ? -j : j);
        fill(c, x - half, y + j, half * 2 + 1, 1, colour);
    }
}

/* A chest: an upright tag, orange until opened and then grey, with its number in the list (0: none). Its
 * digits are k pixels a dot. */
static void chest(const Canvas *c, int opened, int x, int y, int num, int k) {
    static const uint16_t digit[10] = {075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111,
                                       075757, 075717};
    int w = 3 * k + 2, h = 5 * k + 2;
    x -= w / 2;
    y -= h / 2;
    fill(c, x - 1, y - 1, w + 2, h + 2, INK);
    fill(c, x, y, w, h, opened ? OPENED : CHEST);
    if (!num) return;
    for (int row = 0; row < 5; row++)
        for (int col = 0; col < 3; col++)
            if (digit[num % 10] >> ((4 - row) * 3 + (2 - col)) & 1)
                fill(c, x + 1 + col * k, y + 1 + row * k, k, k, INK);
}

/* A mark's picture, centred on x, y; r is its half size (3 and up). */
static void icon(const Canvas *c, int kind, int opened, int x, int y, int r) {
    int d = r * 2 + 1;
    switch (kind) {
    case CLIM_MARK_STAIRS:
        tag(c, x, y, "A", r > 3 ? 2 : 1);
        break;
    case CLIM_MARK_EXIT:                        /* a doorway */
        fill(c, x - r - 1, y - r - 1, d + 2, d + 2, INK);
        fill(c, x - r, y - r, d, d, EXIT);
        fill(c, x - r / 2, y - r / 2, r / 2 * 2 + 1, r + r / 2 + 1, INK);
        break;
    case CLIM_MARK_PIT:                         /* a hole */
        diamond(c, x, y, r + 2, INK);
        diamond(c, x, y, r + 1, PIT);
        fill(c, x - 1, y - 1, 3, 3, INK);
        break;
    case CLIM_MARK_CHEST:
        chest(c, opened, x, y, 0, 1);
        break;
    case CLIM_MARK_DOOR:                        /* a barred door */
        fill(c, x - r - 1, y - r - 1, d + 2, d + 2, INK);
        fill(c, x - r, y - r, d, d, DOOR);
        for (int i = 1; i < d - 1; i += 2) fill(c, x - r + i, y - r + 1, 1, d - 2, INK);
        break;
    case CLIM_MARK_STORY:
        diamond(c, x, y, r + 2, INK);
        diamond(c, x, y, r + 1, STORY);
        fill(c, x, y - r / 2 - 1, 1, r, WHITE);
        fill(c, x, y + r / 2 + 1, 1, 1, WHITE);
        break;
    case CLIM_MARK_EXAMINE:
        diamond(c, x, y, r + 2, INK);
        diamond(c, x, y, r + 1, EXAMINE);
        diamond(c, x, y, r - 2, INK);
        break;
    }
}

static void you(const Canvas *c, int x, int y, int r) {
    int lit = map.ticks / 16 % 2 == 0;
    diamond(c, x, y, r + 4, INK);
    diamond(c, x, y, r + 3, lit ? WHITE : YOU);
    diamond(c, x, y, r + 1, lit ? YOU : WHITE);
}

/* ASCII in the game's script encoding. */
static const char *script(const char *s, char *out, size_t n) {
    size_t i = 0;
    for (; *s && i + 1 < n; s++) {
        unsigned ch = (unsigned char)*s;
        out[i++] = (char)(ch >= 32 && ch < 127 ? clim_ascii_glyph[ch - 32] : 0);
    }
    out[i] = (char)TEXT_END;
    return out;
}

static int text_width(const char *s) {
    char buf[64];
    return clim_desc_text_width(script(s, buf, sizeof buf));
}

static void text(const Canvas *c, int x, int y, const char *s) {
    char buf[64];
    clim_desc_text(c->px, c->stride, x, y, script(s, buf, sizeof buf));
}

static int opened(const ClimMark *m) {
    if (!m->flag[0]) return 0;
    for (int i = 0; i < 2; i++)
        if (m->flag[i] && !(m68k_ram[m->flag[i]] & 0x7F)) return 0;
    return 1;
}

/* A floor's chests in the order they are numbered: top to bottom, then left to right. */
static int chests_of(const ClimFloor *f, const ClimMark *out[CLIM_MAP_MARKS]) {
    int n = 0;
    for (int i = 0; i < f->marks; i++) {
        const ClimMark *m = &f->mark[i];
        if (m->kind != CLIM_MARK_CHEST) continue;
        int at = n++;
        for (; at > 0 && (out[at - 1]->y0 > m->y0 || (out[at - 1]->y0 == m->y0 && out[at - 1]->x0 > m->x0)); at--)
            out[at] = out[at - 1];
        out[at] = m;
    }
    return n;
}

/* The rows a chest takes in the list. */
static int chest_rows(const ClimMark *m) { return m->treasures ? m->treasures : 1; }

static int taken(const ClimMark *m, int i) { return m->flag[i] && m68k_ram[m->flag[i]] & 0x7F; }

/* What the i-th treasure of a chest is, drawn at x, y. */
static void contents(const Canvas *c, const ClimMark *m, int i, int x, int y) {
    if (!map.reveal && !taken(m, i)) {
        text(c, x, y, "?");
        return;
    }
    unsigned v = m->treasures ? m->holds[i] : 0;
    if (!m->treasures) text(c, x, y, "No treasure");
    else if (v & CLIM_CHEST_ITEM) {
        const char *name = clim_map_item_name(m68k_rom, m68k_rom_size, v & 0xFF);
        if (name) clim_desc_text(c->px, c->stride, x, y, name);
    } else if (v) {
        char line[24];
        snprintf(line, sizeof line, "%u meseta", v);
        text(c, x, y, line);
    } else text(c, x, y, "Garbage");
}

static void draw_floor(const Canvas *view, const ClimFloor *f) {
    int x0, y0, x1, y1;
    bounds(f, &x0, &y0, &x1, &y1);
    int vw = view->x1 - view->x0, vh = view->y1 - view->y0;
    float bw = (float)(x1 - x0 + 1), bh = (float)(y1 - y0 + 1);
    float fit = (float)vw / bw < (float)vh / bh ? (float)vw / bw : (float)vh / bh;
    if (fit > 8.f) fit = 8.f;
    float scale = !map.zoomed ? fit : fit * 2.5f < 8.f ? 8.f : fit * 2.5f;
    float mx = map.zoomed ? map.cx : (float)(x0 + x1 + 1) * 0.5f;
    float my = map.zoomed ? map.cy : (float)(y0 + y1 + 1) * 0.5f;
    float left = (float)view->x0 + (float)vw * 0.5f - mx * scale;
    float top = (float)view->y0 + (float)vh * 0.5f - my * scale;

    for (int y = view->y0; y < view->y1; y++) {
        float fy = ((float)y + 0.5f - top) / scale;
        if (fy < 0 || fy >= (float)f->h) continue;
        const uint8_t *row = f->cell + (int)fy * f->w;
        for (int x = view->x0; x < view->x1; x++) {
            float fx = ((float)x + 0.5f - left) / scale;
            if (fx < 0 || fx >= (float)f->w || row[(int)fx] == CLIM_CELL_WALL) continue;
            view->px[y * view->stride + x] =
                row[(int)fx] == CLIM_CELL_HARM && ((x + y) / 2 & 1) ? HARM : FLOOR;
        }
    }

    int r = scale >= 8.f ? 6 : 3;
    /* stairs last: their letters stay readable */
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < f->marks; i++) {
            const ClimMark *m = &f->mark[i];
            if ((m->kind == CLIM_MARK_STAIRS) != pass || m->kind == CLIM_MARK_CHEST) continue;
            if (m->kind == CLIM_MARK_DOOR && opened(m)) continue;
            int x = (int)(left + (float)(m->x0 + m->x1 + 1) * 0.5f * scale);
            int y = (int)(top + (float)(m->y0 + m->y1 + 1) * 0.5f * scale);
            if (m->kind == CLIM_MARK_STAIRS) {
                char label[3] = "?";
                if (m->pair) clim_map_label(m->pair, label);
                tag(view, x, y, label, map.zoomed ? 2 : 1);
            } else {
                icon(view, m->kind, 0, x, y, r);
            }
        }
    const ClimMark *chests[CLIM_MAP_MARKS];
    int count = chests_of(f, chests);
    for (int i = 0; i < count; i++) {
        const ClimMark *m = chests[i];
        chest(view, opened(m), (int)(left + (float)(m->x0 + m->x1 + 1) * 0.5f * scale),
              (int)(top + (float)(m->y0 + m->y1 + 1) * 0.5f * scale), i + 1, map.zoomed ? 2 : 1);
    }
    if (map.floor == map.here)
        you(view, (int)(left + ((float)map.px + 0.5f) * scale), (int)(top + ((float)map.py + 0.5f) * scale),
            map.zoomed ? 4 : 2);
}

static void legend(const Canvas *c, const ClimFloor *f, int x, int y, int room) {
    static const char *const names[CLIM_MARK_KINDS] = {
        [CLIM_MARK_STAIRS] = "Stairs", [CLIM_MARK_EXIT] = "Way out", [CLIM_MARK_PIT] = "Pit",
        [CLIM_MARK_CHEST] = "Chest", [CLIM_MARK_DOOR] = "Door", [CLIM_MARK_STORY] = "Story",
        [CLIM_MARK_EXAMINE] = "Examine",
    };
    static const uint8_t order[] = {CLIM_MARK_STAIRS, CLIM_MARK_EXIT, CLIM_MARK_PIT, CLIM_MARK_CHEST,
                                    CLIM_MARK_DOOR, CLIM_MARK_STORY, CLIM_MARK_EXAMINE};
    int have[CLIM_MARK_KINDS] = {0}, opened_chest = 0, harm = 0;
    for (int i = 0; i < f->marks; i++) {
        const ClimMark *m = &f->mark[i];
        if (m->kind == CLIM_MARK_CHEST && opened(m)) opened_chest = 1;
        else if (m->kind != CLIM_MARK_DOOR || !opened(m)) have[m->kind] = 1;
    }
    for (int i = 0; i < f->w * f->h; i++) harm |= f->cell[i] == CLIM_CELL_HARM;

    /* the rows close up where the key and the chest list would not both fit */
    const ClimMark *chests[CLIM_MAP_MARKS];
    int count = chests_of(f, chests), listed = 0;
    for (int i = 0; i < count; i++) listed += chest_rows(chests[i]);
    int keys = (map.floor == map.here) + opened_chest + harm;
    for (size_t k = 0; k < sizeof order; k++) keys += have[order[k]];
    int step = 16, row = 13;
    if (keys * step + (listed ? 4 + listed * row : 0) > room) step = 13, row = 12;
    if (keys * step + (listed ? 4 + listed * row : 0) > room) step = 11, row = 11;

    const int at = x + 8, label = x + 20;
    if (map.floor == map.here) {
        you(c, at, y + 4, 1);
        text(c, label, y, "You");
        y += step;
    }
    for (size_t k = 0; k < sizeof order; k++) {
        int kind = order[k];
        if (have[kind]) {
            icon(c, kind, 0, at, y + 4, 3);
            text(c, label, y, names[kind]);
            y += step;
        }
        if (kind == CLIM_MARK_CHEST && opened_chest) {
            icon(c, kind, 1, at, y + 4, 3);
            text(c, label, y, "Opened");
            y += step;
        }
    }
    if (harm) {
        for (int j = 0; j < 7; j++)
            for (int i = 0; i < 7; i++) fill(c, at - 3 + i, y + 1 + j, 1, 1, (i + j) / 2 & 1 ? HARM : FLOOR);
        text(c, label, y, "Harmful");
        y += step;
    }
    y += 4;
    for (int i = 0; i < count; i++) {
        const ClimMark *m = chests[i];
        chest(c, opened(m), at, y + 4, i + 1, 2);
        for (int t = 0; t < chest_rows(m); t++, y += row) contents(c, m, t, label, y);
    }
}

void clim_map_draw(uint32_t *px, int stride, int w, int h) {
    /* the second is the button that shows and hides what unopened chests hold */
    static const char *const hints[][3] = {
        [CLIM_MAP_KEYS] = {"C zoom   X close", "Z", "PgUp PgDn floor"},
        [CLIM_MAP_PAD] = {"B zoom   A close", "X", "LB RB floor"},
        [CLIM_MAP_PAD_SWAPPED] = {"A zoom   B close", "Y", "L R floor"},
        [CLIM_MAP_SWITCH] = {"A zoom   B close", "Y", "L R floor"},
        [CLIM_MAP_TOUCH] = {"C zoom   B close", "A", "FLOOR - +"},
    };
    if (map.state != OPEN) return;
    Canvas all = {px, stride, 0, 0, w, h};
    fill(&all, 0, 0, w, h, PAPER);
    int cols = w / 8, left = (w - cols * 8) / 2;

    if (!map.dungeon.floors) {
        const char *none = "There is no map of this place.";
        clim_desc_box(px, stride, (w - 26 * 8) / 2, h / 2 - 16, 26, 4);
        text(&all, (w - text_width(none)) / 2, h / 2 - 4, none);
        return;
    }
    const ClimFloor *f = &map.dungeon.floor[map.floor];

    Canvas view = {px, stride, left, TOP, left + cols * 8 - LEGEND, h - BOTTOM};
    draw_floor(&view, f);

    clim_desc_box(px, stride, left, 0, cols, 3);
    text(&all, left + 8, 8, clim_place_name(f->level));
    char line[48];
    if (map.dungeon.floors > 1) {
        snprintf(line, sizeof line, "%s%d of %d%s", map.floor > 0 ? "< " : "", map.floor + 1,
                 map.dungeon.floors, map.floor + 1 < map.dungeon.floors ? " >" : "");
        text(&all, left + 24 + text_width(clim_place_name(f->level)), 8, line);
    }

    int lx = left + cols * 8 - LEGEND;
    clim_desc_box(px, stride, lx, TOP, LEGEND / 8, (h - TOP - BOTTOM) / 8);
    legend(&all, f, lx + 6, TOP + 10, h - TOP - BOTTOM - 18);

    clim_desc_box(px, stride, left, h - BOTTOM, cols, 3);
    const char *const *keys = hints[map.device];
    int hidden = 0;
    for (int i = 0; i < f->marks; i++)
        hidden |= f->mark[i].kind == CLIM_MARK_CHEST && !opened(&f->mark[i]);
    char hint[64];
    if (hidden) snprintf(hint, sizeof hint, "%s   %s %s   %s", keys[0], keys[1], map.reveal ? "hide" : "show", keys[2]);
    else snprintf(hint, sizeof hint, "%s   %s", keys[0], keys[2]);
    text(&all, (w - text_width(hint)) / 2, h - BOTTOM + 8, hint);
}
