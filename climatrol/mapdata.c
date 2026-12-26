/*
 * A floor as the game loads it (LoadLevelData): LevelData names two chunk layouts, a collision table and an
 * exit list. A layout byte is a chunk of 32 x 32 px; the collision byte of that chunk has a bit for each of
 * its four cells that blocks (bits 0-3, loc_6DE8's order) and one that is stairs, a pit or worse (bits 4-7,
 * loc_6F56). Where stairs lead is the exit list's (loc_6E4E). Objects, chests among them, are
 * LevelSpriteData's.
 */
#include "mapdata.h"

#include "places.h"

#include <stdlib.h>
#include <string.h>

enum {
    FIRST_DUNGEON = 0x10,               /* LevelID_EsperMansionB1: from here an Escapipe works */
    LEVELS = 0x65,
    LEVEL_BYTES = 20,
    PIT_FIRST = 0x4E,
    EVENT_FLAGS = 0xC700, CHEST_FLAGS = 0xC780,
    LAYOUT_MAX = 0x1800 + 32,           /* $9000 to $A800 */
};

typedef struct {
    const uint8_t *rom;
    size_t size;
} Rom;

static unsigned r8(const Rom *r, uint32_t a) { return a < r->size ? r->rom[a] : 0xFF; }
static unsigned r16(const Rom *r, uint32_t a) { return r8(r, a) << 8 | r8(r, a + 1); }
static uint32_t r24(const Rom *r, uint32_t a) { return (uint32_t)r8(r, a + 1) << 16 | r16(r, a + 2); }

/* DecompressArt2: blocks of 32 bytes. A header byte counts the values that repeat, each with a mask of the
 * places it takes; the rest are literal. A negative header ends the data. */
static size_t unpack(const Rom *r, uint32_t at, uint8_t *out, size_t cap) {
    size_t n = 0;
    while (at < r->size && n + 32 <= cap) {
        unsigned groups = r8(r, at++);
        if (groups & 0x80) break;
        uint8_t block[32];
        uint32_t taken = 0;
        for (unsigned g = 0; g < groups; g++) {
            uint8_t value = (uint8_t)r8(r, at++);
            uint32_t mask = (uint32_t)r16(r, at) << 16 | r16(r, at + 2);
            at += 4;
            taken |= mask;
            for (int i = 0; i < 32; i++)
                if (mask & (0x80000000u >> i)) block[i] = value;
        }
        for (int i = 0; i < 32; i++)
            if (!(taken & (0x80000000u >> i))) block[i] = (uint8_t)r8(r, at++);
        memcpy(out + n, block, 32);
        n += 32;
    }
    return n;
}

const char *clim_map_item_name(const uint8_t *rom, size_t size, unsigned id) {
    const Rom r = {rom, size};
    if (!rom || id > 127) return NULL;
    uint32_t a = r24(&r, clim_map_names_at + 4 * id);
    for (unsigned n = 0; n < 32 && a + n < size; n++)
        if (rom[a + n] == 0xC4) return n ? (const char *)rom + a : NULL;
    return NULL;
}

int clim_map_is_dungeon(unsigned level) {
    return level >= FIRST_DUNGEON && level < LEVELS && clim_place_name(level);
}

static int same_dungeon(unsigned a, unsigned b) {
    const char *x = clim_place_name(a), *y = clim_place_name(b);
    if (!x || !y || !clim_map_is_dungeon(a) || !clim_map_is_dungeon(b)) return 0;
    size_t n = strcspn(x, ",");
    return n == strcspn(y, ",") && !strncmp(x, y, n);
}

/* "B2" is -2, the ground floor 0, "3rd floor" 3: from the name. */
static int height_of(unsigned level) {
    const char *s = strchr(clim_place_name(level), ',');
    if (!s) return 0;
    s += 2;
    if (*s == 'B') return -atoi(s + 1);
    return atoi(s);                     /* "ground floor" is 0 */
}

static ClimMark *add_mark(ClimFloor *f, int kind, int x, int y) {
    if (f->marks >= CLIM_MAP_MARKS) return NULL;
    ClimMark *m = &f->mark[f->marks++];
    memset(m, 0, sizeof *m);
    m->kind = (uint8_t)kind;
    m->x0 = m->x1 = (int16_t)x;
    m->y0 = m->y1 = (int16_t)y;
    m->to_level = -1;
    return m;
}

/* While a floor is being read: a special cell that leads out, or nowhere the party can stand. */
enum { CELL_OUT = 3, CELL_REACHED = 0x80 };

/* A special cell that leads: add it to the mark it touches, or make one. */
static void add_special(ClimFloor *f, int kind, int x, int y, int to, int to_x, int to_y) {
    for (int i = 0; i < f->marks; i++) {
        ClimMark *m = &f->mark[i];
        int gap = kind == CLIM_MARK_EXIT ? 3 : 1;     /* one doorway can have posts in it */
        if (m->kind != kind || m->to_level != to || x < m->x0 - gap || x > m->x1 + gap || y < m->y0 - gap ||
            y > m->y1 + gap)
            continue;
        if (kind == CLIM_MARK_STAIRS && (m->to_x != to_x || m->to_y != to_y)) continue;
        if (x < m->x0) m->x0 = (int16_t)x;
        if (x > m->x1) m->x1 = (int16_t)x;
        if (y < m->y0) m->y0 = (int16_t)y;
        if (y > m->y1) m->y1 = (int16_t)y;
        return;
    }
    ClimMark *m = add_mark(f, kind, x, y);
    if (!m) return;
    m->to_level = (int16_t)to;
    m->to_x = (int16_t)to_x;
    m->to_y = (int16_t)to_y;
}

/* The ways out are collected apart: whole borders of a map lead out, and only their doorways are marked. */
typedef struct {
    int16_t x, y, to, to_x, to_y;
} Way;

typedef struct {
    Way way[CLIM_MAP_SIDE * 48];
    int n;
} Ways;

static void leads(ClimFloor *f, Ways *out, int x, int y, int to, int to_x, int to_y) {
    if (same_dungeon(f->level, (unsigned)to)) {
        add_special(f, CLIM_MARK_STAIRS, x, y, to, to_x, to_y);
        return;
    }
    f->cell[y * f->w + x] = CELL_OUT;
    if (out->n < (int)(sizeof out->way / sizeof out->way[0]))
        out->way[out->n++] = (Way){(int16_t)x, (int16_t)y, (int16_t)to, (int16_t)to_x, (int16_t)to_y};
}

static void pit(const Rom *r, ClimFloor *f, int x, int y) {
    unsigned i = f->level >= PIT_FIRST ? f->level - PIT_FIRST : 0;
    uint32_t at = clim_map_pits_at + i * 3;
    int to = f->level + (int8_t)r8(r, at);
    add_special(f, CLIM_MARK_PIT, x, y, to, x + (int8_t)r8(r, at + 2) * 2, y + (int8_t)r8(r, at + 1) * 2);
}

/* loc_6F56: what standing on the special cell (x, y) of a chunk does. */
static void special(const Rom *r, ClimFloor *f, Ways *out, unsigned style, uint32_t exits, unsigned chunk, int x,
                    int y) {
    unsigned level = f->level;
    uint32_t def = clim_map_exits_at + (level - 4) * 3;
    if (style == 2 && (chunk == 0x53 || chunk == 0x72)) {
        leads(f, out, x, y, (int)r8(r, def), (int)r8(r, def + 2), (int)r8(r, def + 1));
        return;
    }
    if (style == 3) {
        if (chunk == 0x63) { f->cell[y * f->w + x] = CLIM_CELL_HARM; return; }
        if (chunk >= 0x50 && chunk <= 0x62) {
            if (level == 0x15) { add_special(f, CLIM_MARK_PIT, x, y, (int)level - 1, 0x60 >> 4, 0xC0 >> 4); return; }
            if (level == 0x16) {
                int low = y < 0x10;
                add_special(f, CLIM_MARK_PIT, x, y, (int)level - 1, (low ? 0x340 : 0x2C0) >> 4,
                            (low ? 0xA0 : 0x220) >> 4);
                return;
            }
        }
    }
    if (style == 5) {
        if (chunk == 0x1A || chunk == 0x46 || chunk == 0x77 || chunk == 0x78) {
            f->cell[y * f->w + x] = CLIM_CELL_HARM;
            return;
        }
        if (chunk == 0x3A) { pit(r, f, x, y); return; }
    }
    if (style == 6) {
        if (chunk == 4) { pit(r, f, x, y); return; }
        if (chunk == 0x33) return;      /* an event of the story, not a way anywhere */
    }
    /* The exit list: y, x, type, then for a type of 0 the level and the cell arrived on. A listed cell
     * takes a party within two cells above and left of it. */
    for (uint32_t a = exits; r8(r, a) != 0xFF; a += 6) {
        int ey = (int)r8(r, a), ex = (int)r8(r, a + 1);
        if (x > ex || x + 2 < ex || y > ey || y + 2 < ey) continue;
        if (!r8(r, a + 2)) leads(f, out, x, y, (int)r8(r, a + 3), (int)r8(r, a + 5), (int)r8(r, a + 4));
        return;
    }
    leads(f, out, x, y, (int)r8(r, def), (int)r8(r, def + 2), (int)r8(r, def + 1));
}

/* One object record's chest. `kind` is the record's low two bits: 2 is a treasure chest, `param` its number;
 * 0 is an event that looks like one. A second treasure on the same spot is given after the first. */
static void chest(const Rom *r, ClimFloor *f, int x, int y, unsigned kind, unsigned param) {
    ClimMark *m = NULL;
    for (int i = 0; i < f->marks; i++)
        if (f->mark[i].kind == CLIM_MARK_CHEST && f->mark[i].x0 == x && f->mark[i].y0 == y) m = &f->mark[i];
    if (!m) m = add_mark(f, CLIM_MARK_CHEST, x, y);
    if (!m) return;
    uint16_t flag = (uint16_t)((kind ? CHEST_FLAGS : EVENT_FLAGS) + param);
    if (kind != 2 || !param || param > clim_map_chest_count) {
        m->flag[0] = flag;
        return;
    }
    if (m->treasures == 2) return;
    int i = m->treasures++;
    m->flag[i] = flag;
    m->number[i] = (uint8_t)param;
    m->holds[i] = (uint16_t)r16(r, clim_map_chests_at + 2 * (param - 1));
}

static void objects(const Rom *r, ClimFloor *f) {
    uint32_t a = clim_map_sprites_at + r16(r, clim_map_sprites_at + f->level * 2);
    for (int n = 0; n < 32 && r16(r, a); n++, a += 6) {
        unsigned id = (r8(r, a) >> 2) + 0x14u, table = r8(r, a) & 3, param = r8(r, a + 1);
        int x = (int)(r16(r, a + 2) >> 4), y = (int)(r16(r, a + 4) >> 4);
        ClimMark *m;
        switch (id) {
        case 0x39: case 0x3A:           /* treasure chests */
            chest(r, f, x, y, table, param);
            break;
        case 0x3B: case 0x3C:           /* doors: keys and cards, dynamite */
            m = add_mark(f, CLIM_MARK_DOOR, x, y);
            if (m) m->flag[0] = (uint16_t)(EVENT_FLAGS + param);
            break;
        case 0x1B: case 0x28: case 0x29: case 0x2A: case 0x2E: case 0x2F: case 0x30: case 0x32: case 0x33:
            add_mark(f, CLIM_MARK_STORY, x, y);
            break;
        case 0x31:                      /* stands on the same spot as $33 */
            break;
        case 0x37: case 0x38:           /* unseen blocks that answer the A button */
            add_mark(f, CLIM_MARK_EXAMINE, x, y);
            break;
        }
    }
    /* LoadSpritesInLevel adds these itself. On $11 both go into one object slot, so chest 15 is there until it
     * has been opened and chest 14 on the next visit. */
    if (f->level == 0x11) {
        chest(r, f, 0xD8 >> 4, 0xF8 >> 4, 2, 0x0F);
        chest(r, f, 0xD8 >> 4, 0xF8 >> 4, 2, 0x0E);
    }
    if (f->level == 0x63) chest(r, f, 0x210 >> 4, 0xD8 >> 4, 0, 0x35);
}

/* Floor the party can get to, spreading from everything marked on the floor. The rest is drawn as wall. */
static int reach(const Rom *r, ClimFloor *f) {
    int *stack = malloc((size_t)f->w * (size_t)f->h * sizeof *stack);
    if (!stack) return 0;
    int top = 0;
#define PUSH(px, py)                                                                                          \
    do {                                                                                                      \
        int x_ = (px), y_ = (py);                                                                             \
        if (x_ >= 0 && y_ >= 0 && x_ < f->w && y_ < f->h) {                                                   \
            uint8_t *c_ = &f->cell[y_ * f->w + x_];                                                           \
            if (*c_ == CLIM_CELL_FLOOR || *c_ == CLIM_CELL_HARM) {                                            \
                *c_ |= CELL_REACHED;                                                                          \
                stack[top++] = y_ * f->w + x_;                                                                \
            }                                                                                                 \
        }                                                                                                     \
    } while (0)
    for (int i = 0; i < f->marks; i++) {
        const ClimMark *m = &f->mark[i];
        for (int y = m->y0 - 1; y <= m->y1 + 1; y++)
            for (int x = m->x0 - 1; x <= m->x1 + 1; x++) PUSH(x, y);
    }
    /* and from wherever the party can arrive: every map's exit list, and the unlisted exits */
    for (unsigned l = 0; l < LEVELS; l++) {
        uint32_t a = r24(r, clim_map_levels_at + l * LEVEL_BYTES + 14);
        for (int n = 0; n < 128 && r8(r, a) != 0xFF; n++, a += 6)
            if (!r8(r, a + 2) && r8(r, a + 3) == f->level) PUSH((int)r8(r, a + 5), (int)r8(r, a + 4));
        uint32_t def = clim_map_exits_at + (l - 4) * 3;
        if (l >= 4 && r8(r, def) == f->level) PUSH((int)r8(r, def + 2), (int)r8(r, def + 1));
    }
    while (top) {
        int at = stack[--top], x = at % f->w, y = at / f->w;
        PUSH(x - 1, y);
        PUSH(x + 1, y);
        PUSH(x, y - 1);
        PUSH(x, y + 1);
    }
#undef PUSH
    free(stack);
    return 1;
}

static void doorways(ClimFloor *f, const Ways *out) {
    for (int i = 0; i < out->n; i++) {
        const Way *w = &out->way[i];
        int at = w->y * f->w + w->x;
        if ((w->x > 0 && f->cell[at - 1] & CELL_REACHED) || (w->x + 1 < f->w && f->cell[at + 1] & CELL_REACHED) ||
            (w->y > 0 && f->cell[at - f->w] & CELL_REACHED) ||
            (w->y + 1 < f->h && f->cell[at + f->w] & CELL_REACHED))
            add_special(f, CLIM_MARK_EXIT, w->x, w->y, w->to, w->to_x, w->to_y);
    }
    for (int i = 0; i < f->w * f->h; i++)
        f->cell[i] = f->cell[i] & CELL_REACHED ? (uint8_t)(f->cell[i] & ~CELL_REACHED) : CLIM_CELL_WALL;
}

static int load_floor(const Rom *r, ClimFloor *f, unsigned level) {
    memset(f, 0, sizeof *f);
    f->level = (uint8_t)level;
    uint32_t e = clim_map_levels_at + level * LEVEL_BYTES;
    unsigned style = r8(r, e) & 0x0F, dims = r8(r, e + 1), flags = r8(r, e + 10);
    int cw = (int)(dims & 0x0F) * 8, ch = (int)(dims >> 4) * 8;   /* chunks */
    if (!cw || !ch) return 0;
    f->w = cw * 2;
    f->h = ch * 2;
    uint8_t layout[LAYOUT_MAX];
    size_t n = unpack(r, r24(r, e + (flags & 0x70 ? 2 : 6)), layout, sizeof layout);
    if (n < (size_t)(cw * ch)) return 0;
    f->cell = malloc((size_t)f->w * (size_t)f->h);
    Ways *out = malloc(sizeof *out);
    if (!f->cell || !out) {
        free(out);
        free(f->cell);
        return 0;
    }
    out->n = 0;
    uint32_t collision = r24(r, e + 10), exits = r24(r, e + 14);
    for (int y = 0; y < f->h; y++)
        for (int x = 0; x < f->w; x++) {
            unsigned chunk = layout[(y / 2) * cw + x / 2];
            unsigned bits = r8(r, collision + chunk), q = (unsigned)((y & 1) * 2 + (x & 1));
            int is_special = (bits >> (q + 4)) & 1;
            f->cell[y * f->w + x] = (bits >> q) & 1 && !is_special ? CLIM_CELL_WALL : CLIM_CELL_FLOOR;
            if (is_special) special(r, f, out, style, exits, chunk, x, y);
        }
    objects(r, f);
    int ok = reach(r, f);
    if (ok) doorways(f, out);
    else free(f->cell);
    free(out);
    return ok;
}

/* The end on `g` of the stairs `m`: those leading back to `level`, nearest where `m` arrives. */
static int other_end(const ClimFloor *g, const ClimMark *m, unsigned level) {
    int best = -1, best_d = 9;
    for (int i = 0; i < g->marks; i++) {
        const ClimMark *o = &g->mark[i];
        if (o == m || o->kind != CLIM_MARK_STAIRS || o->to_level != (int)level) continue;
        int dx = m->to_x < o->x0 ? o->x0 - m->to_x : m->to_x > o->x1 ? m->to_x - o->x1 : 0;
        int dy = m->to_y < o->y0 ? o->y0 - m->to_y : m->to_y > o->y1 ? m->to_y - o->y1 : 0;
        if (dx + dy < best_d) {
            best_d = dx + dy;
            best = i;
        }
    }
    return best;
}

static void pair_stairs(ClimDungeon *d) {
    unsigned next = 1;
    for (int i = 0; i < d->floors; i++)
        for (int k = 0; k < d->floor[i].marks; k++) {
            ClimMark *m = &d->floor[i].mark[k];
            if (m->kind != CLIM_MARK_STAIRS || m->pair || next > 255) continue;
            m->pair = (uint8_t)next;
            for (int j = 0; j < d->floors; j++) {
                if (d->floor[j].level != m->to_level) continue;
                int o = other_end(&d->floor[j], m, d->floor[i].level);
                if (o >= 0 && !d->floor[j].mark[o].pair) d->floor[j].mark[o].pair = (uint8_t)next;
            }
            next++;
        }
}

void clim_map_label(unsigned pair, char out[3]) {
    unsigned n = pair - 1;
    out[0] = out[1] = out[2] = 0;
    if (n < 26) out[0] = (char)('A' + n);
    else {
        out[0] = (char)('A' + n / 26 - 1);
        out[1] = (char)('A' + n % 26);
    }
}

void clim_map_free(ClimDungeon *d) {
    for (int i = 0; i < d->floors; i++) free(d->floor[i].cell);
    d->floors = 0;
}

int clim_map_load(ClimDungeon *d, const uint8_t *rom, size_t size, unsigned level) {
    const Rom r = {rom, size};
    d->floors = 0;
    if (!rom || !clim_map_is_dungeon(level)) return 0;
    for (unsigned l = FIRST_DUNGEON; l < LEVELS && d->floors < CLIM_MAP_FLOORS; l++) {
        if (!same_dungeon(level, l)) continue;
        /* two maps of one name (Gaira and its copy): only the one the party is on */
        if (l != level && !strcmp(clim_place_name(l), clim_place_name(level))) continue;
        int at = d->floors;
        while (at > 0 && height_of(d->floor[at - 1].level) > height_of(l)) at--;
        memmove(&d->floor[at + 1], &d->floor[at], (size_t)(d->floors - at) * sizeof d->floor[0]);
        if (load_floor(&r, &d->floor[at], l)) d->floors++;
        else memmove(&d->floor[at], &d->floor[at + 1], (size_t)(d->floors - at) * sizeof d->floor[0]);
    }
    pair_stairs(d);
    for (int i = 0; i < d->floors; i++)
        if (d->floor[i].level == level) return 1;
    clim_map_free(d);
    return 0;
}
