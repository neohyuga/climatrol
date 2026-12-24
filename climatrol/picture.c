/*
 * The enemy's record in EnemyData holds its 15 colours, its art (the game's own compression) and its frames:
 * whole bodies as tile maps, moving parts and effects as sprite lists. The field's four palettes and much of VRAM
 * are taken while the Bestiary is up, so the port draws the picture itself instead of loading it.
 *
 * The animations are the battle's (Battle_AnimateSprites in ps2.asm): a script of frame numbers for each
 * enemy and action, one step every few video frames. A step of $80 or more is an event; some set off an effect,
 * a second object with a script of its own that shares the enemy's art. The battle clears the plane it draws on
 * every frame, so a picture is only what the objects show at that moment.
 */
#include "picture.h"

#include "bestiary.h"
#include "desc.h"
#include "m68k.h"

#include <stddef.h>

enum {
    ENEMIES = 126,                  /* the records EnemyData has */
    RECORD = 64, ART_AT = 30, MAP_AT = 58,
    TILES_MAX = 512,
    MOTHER_BRAIN = 126, BODY_STEP = 28,
    GAME_SCREEN = 0xF600, SCREEN_LEVEL = 0x0C, WINDOW_COUNT = 0xDE04,
    CENTRE_X = 152,                 /* over the list, leaving the details in view */
    SCREEN_W = 320, SCREEN_H = 224,
    TECH_AT = 46, RATE_AT = 47, DUR_AT = 51, FX_AT = 52,
    /* The enemy's place in the game's terms: sprites are at screen + 128, and it stands at y $F8. */
    HOME_X = 160, HOME_Y = 120,
    TARGET_Y = 72,                  /* what a technique throws at a character */
    EFFECTS = 16, EFFECT_DUR = 1, RAIN_DUR = 7, RAIN_ID = 0x7F,
    PAUSE = 45, LONGEST = 1500,     /* video frames: between two showings, and the most one takes */
    IDLE = 0, ATTACK, TECHNIQUE, KINDS,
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

/* An enemy or one of its effects, as the battle's objects. x, y: screen position of its anchor. */
typedef struct {
    int on, hidden, frame, pos, count, dur, x, y, thrown;    /* thrown: at a character */
    uint32_t script;
} Obj;

typedef struct {
    uint32_t rec, maps;
    int id, kind, over;             /* over: an attack or technique has finished */
    unsigned rain;                  /* where Dark Force's next flash falls */
    Obj body, fx[EFFECTS];
} Scene;

static uint32_t script_of(uint32_t table, int id) { return table + r16(table + 2u * (unsigned)id); }

static int s8(unsigned v) { return (int8_t)v; }
static int s16(unsigned v) { return (int16_t)v; }

static Obj object(uint32_t script, int dur, int x, int y) {
    Obj o = { .on = 1, .hidden = 1, .dur = dur, .x = x, .y = y, .script = script };
    return o;
}

static Obj *spawn(Scene *s, uint32_t table, int id, int dur, int x, int y) {
    for (int i = 0; i < EFFECTS; i++)
        if (!s->fx[i].on) {
            s->fx[i] = object(script_of(table, id), dur, x, y);
            return &s->fx[i];
        }
    return NULL;
}

/* One video frame of one object. */
static void step(Scene *s, Obj *o) {
    if (--o->count >= 0) return;
    o->count = o->dur;
    unsigned b = r8(o->script + (unsigned)o->pos++);
    int body = o == &s->body;
    if (b == 0xFF) {
        if (body && s->kind != IDLE && !s->over) {      /* the action is done: stand again */
            s->over = 1;
            o->script = script_of(clim_anim_idle_at, s->id);
        } else if (!body) {
            o->on = 0;
            return;
        }
        o->pos = 1;
        b = r8(o->script);
    }
    if (b < 0x80) {
        o->hidden = !b;
        if (b) o->frame = (int)b - 1;
        return;
    }
    int dx = -2 * (int)r8(s->rec + FX_AT + 1);
    switch (b) {
    case 0xFE: o->on = 0; break;
    case 0xF0:                                          /* the attack's effect */
        spawn(s, clim_anim_effect_at, s->id, EFFECT_DUR, HOME_X + dx, 2 * (int)r8(s->rec + FX_AT) - 128);
        break;
    case 0xEF:                                          /* the technique's */
        spawn(s, clim_anim_cast_at, s->id, EFFECT_DUR, HOME_X + dx, 2 * (int)r8(s->rec + FX_AT + 2) - 128);
        break;
    case 0xF9: case 0xFA: case 0xFB: case 0xFC:         /* on a character: here, straight ahead */
        /* Some throw again as they land, for as long as the character reels: once is enough here. */
        if (!o->thrown) {
            Obj *e = spawn(s, clim_anim_cast_at, s->id, EFFECT_DUR, HOME_X - 0x18, TARGET_Y);
            if (e) e->thrown = 1;
        }
        break;
    case 0xF7:                                          /* another effect, named by the next byte */
        spawn(s, clim_anim_cast_at, (int)r8(o->script + (unsigned)o->pos), EFFECT_DUR, o->x, o->y);
        o->pos++;
        break;
    case 0xF6:                                          /* somewhere at random */
        s->rain = s->rain * 75u + 74u;
        spawn(s, clim_anim_effect_at, RAIN_ID, RAIN_DUR, (int)(s->rain >> 3 & 0xF8) + 0x20,
              (int)(s->rain >> 9 & 0x38) + 0x30);
        break;
    default: break;                                     /* a hit: nothing to show here */
    }
}

static void scene_start(Scene *s, int id, int kind) {
    static const uint32_t *const tables[KINDS] = { &clim_anim_idle_at, &clim_anim_attack_at, &clim_anim_tech_at };
    *s = (Scene){ .id = id, .kind = kind, .rain = 1 };
    s->rec = clim_enemy_data_at + (uint32_t)(id - 1) * RECORD;
    s->maps = r32(s->rec + MAP_AT);
    s->body = object(script_of(*tables[kind], id), (int)r8(s->rec + DUR_AT), HOME_X, HOME_Y);
    /* An action may open on an event: the enemy is still standing as it was. */
    unsigned stand = r8(script_of(clim_anim_idle_at, id));
    s->body.hidden = !stand;
    s->body.frame = (int)stand - 1;
}

static void scene_step(Scene *s) {
    step(s, &s->body);
    for (int i = 0; i < EFFECTS; i++)
        if (s->fx[i].on) step(s, &s->fx[i]);
}

/* Video frames from the start of one showing to the start of the next. */
static int period(int id, int kind) {
    Scene s;
    scene_start(&s, id, kind);
    if (kind == IDLE) {
        int steps = 1;
        while (steps < 256 && r8(s.body.script + (unsigned)steps) != 0xFF) steps++;
        return steps * (s.body.dur + 1);
    }
    for (int t = 1; t < LONGEST; t++) {
        scene_step(&s);
        int busy = !s.over;
        for (int i = 0; i < EFFECTS; i++) busy |= s.fx[i].on;
        if (!busy) return t + PAUSE;
    }
    return LONGEST;
}

typedef struct { int x0, y0, x1, y1; } Rect;

typedef struct {
    uint32_t *px;                   /* NULL: only measure */
    int stride, w, h, ox, oy, id;
    uint32_t rec;
    const uint8_t *art;
    int tiles;
    Rect seen;
} Canvas;

/* One 8x8 tile at scene position x, y; `cell` holds the flips. */
static void put_tile(Canvas *c, int x, int y, int t, unsigned cell) {
    if (t < 0 || t >= c->tiles) return;
    if (x < c->seen.x0) c->seen.x0 = x;
    if (y < c->seen.y0) c->seen.y0 = y;
    if (x + 8 > c->seen.x1) c->seen.x1 = x + 8;
    if (y + 8 > c->seen.y1) c->seen.y1 = y + 8;
    if (!c->px) return;
    for (int j = 0; j < 8; j++) {
        const uint8_t *line = &c->art[t * 32 + (cell & 0x1000 ? 7 - j : j) * 4];
        int dy = c->oy + y + j;
        if (dy < 0 || dy >= c->h) continue;
        for (int i = 0; i < 8; i++) {
            int sx = cell & 0x800 ? 7 - i : i, dx = c->ox + x + i;
            unsigned v = sx & 1 ? line[sx / 2] & 15u : line[sx / 2] >> 4;
            if (v && dx >= 0 && dx < c->w) c->px[dy * c->stride + dx] = colour(word_for(c->id, c->rec, v));
        }
    }
}

/* A frame starts with 0 or $80 and up for a tile map (x, y, width - 1, height - 1, the cells), else it is a
 * sprite list: a count, then y, size, tile and x for each. The art starts at tile 1; 0 is blank. */
static int is_map(uint32_t frame) { return !r8(frame) || r8(frame) >= 0x80; }

static void put_map(Canvas *c, uint32_t frame, const Obj *o) {
    int cols = (int)r8(frame + 4) + 1, rows = (int)r8(frame + 5) + 1;
    if (cols > 40 || rows > 28) return;
    int x = (o->x + s16(r16(frame))) & ~7, y = (o->y + s16(r16(frame + 2))) & ~7;
    for (int cy = 0; cy < rows; cy++)
        for (int cx = 0; cx < cols; cx++) {
            unsigned cell = r16(frame + 6 + 2u * (unsigned)(cy * cols + cx));
            put_tile(c, x + cx * 8, y + cy * 8, (int)(cell & 0x7FF) - 1, cell);
        }
}

static void put_sprites(Canvas *c, uint32_t frame, const Obj *o) {
    for (int n = (int)r8(frame) - 1; n >= 0; n--) {     /* the first is in front */
        uint32_t a = frame + 1 + 5u * (unsigned)n;
        int y = o->y + s8(r8(a)), x = o->x + s8(r8(a + 4));
        unsigned size = r8(a + 1), cell = r16(a + 2);
        int cols = (int)(size >> 2 & 3) + 1, rows = (int)(size & 3) + 1;
        for (int cx = 0; cx < cols; cx++)
            for (int cy = 0; cy < rows; cy++) {
                int tx = cell & 0x800 ? cols - 1 - cx : cx, ty = cell & 0x1000 ? rows - 1 - cy : cy;
                put_tile(c, x + cx * 8, y + cy * 8, (int)(cell & 0x7FF) - 1 + tx * rows + ty, cell);
            }
    }
}

/* Tile maps are on a plane behind every sprite; among sprites the enemy is in front of its effects. */
static void put_scene(Canvas *c, const Scene *s) {
    for (int sprites = 0; sprites < 2; sprites++)
        for (int i = EFFECTS; i >= 0; i--) {
            const Obj *o = i ? &s->fx[i - 1] : &s->body;
            if (!o->on || o->hidden) continue;
            uint32_t frame = s->maps + r16(s->maps + 2u * (unsigned)o->frame);
            if (is_map(frame) == sprites) continue;
            if (sprites) put_sprites(c, frame, o);
            else put_map(c, frame, o);
        }
}

/* The animations this enemy uses in battle, a bit each: one always using its technique never just attacks. */
static unsigned kinds_of(int id) {
    uint32_t rec = clim_enemy_data_at + (uint32_t)(id - 1) * RECORD;
    unsigned kinds = 1u << IDLE, tech = r8(rec + TECH_AT);
    if (!tech || r8(rec + RATE_AT) != 0xFF) kinds |= 1u << ATTACK;
    if (tech) kinds |= 1u << TECHNIQUE;
    return kinds;
}

/* Everything any of them covers, so the box holds still. */
static Rect extent(const Canvas *art, int id) {
    Canvas c = *art;
    c.px = NULL;
    c.seen = (Rect){ 1000, 1000, -1000, -1000 };
    for (int kind = 0; kind < KINDS; kind++) {
        if (!(kinds_of(id) >> kind & 1)) continue;
        Scene s;
        scene_start(&s, id, kind);
        for (int t = period(id, kind); t > 0; t--) {
            scene_step(&s);
            put_scene(&c, &s);
        }
    }
    /* No further than the battle's screen: the unused enemies 41 and 42 throw things far off it. */
    Rect r = c.seen;
    if (r.x0 < 0) r.x0 = 0;
    if (r.y0 < 0) r.y0 = 0;
    if (r.x1 > SCREEN_W) r.x1 = SCREEN_W;
    if (r.y1 > SCREEN_H) r.y1 = SCREEN_H;
    return r;
}

/* A small triangle pointing left (dir -1) or right, its point towards dir. */
static void arrow(uint32_t *px, int stride, int x, int y, int dir, uint32_t ink) {
    for (int i = 0; i < 4; i++)
        for (int j = i; j < 7 - i; j++) px[(y + j) * stride + x + (dir > 0 ? i : 3 - i)] = ink;
}

void clim_picture_draw(uint32_t *px, int stride, int w, int h) {
    static uint8_t art[TILES_MAX * 32];
    static int shown, kind, t, length, tiles;
    static Rect area;
    int id = clim_bestiary_picture(), pressed = clim_bestiary_take_step();
    if (id < 1 || id > ENEMIES) {
        shown = kind = 0;
        return;
    }
    if (w != 320 || m68k_ram[GAME_SCREEN] != SCREEN_LEVEL) return;
    if (!(m68k_ram[WINDOW_COUNT + 1] & 15)) return;     /* the Bestiary's windows are gone */

    uint32_t rec = clim_enemy_data_at + (uint32_t)(id - 1) * RECORD;
    unsigned kinds = kinds_of(id);
    int changed = id != shown;
    if (changed) tiles = decompress(r32(rec + ART_AT), art);
    Canvas c = { .px = px, .stride = stride, .w = w, .h = h, .id = id, .rec = rec, .art = art, .tiles = tiles };
    if (changed) area = extent(&c, id);
    for (int dir = pressed < 0 ? -1 : 1; pressed; pressed -= dir) {
        do kind = (kind + dir + KINDS) % KINDS;
        while (!(kinds >> kind & 1));
        changed = 1;
    }
    if (!(kinds >> kind & 1)) kind = IDLE;              /* the cursor moved to one without it */
    if (changed) {
        shown = id;
        t = 0;
        length = period(id, kind);
    }
    if (area.x1 <= area.x0) return;

    /* A cell of border and paper around it, and a row for the animation's name. What fills the screen gets
     * what fits. */
    int cols = (area.x1 - area.x0) / 8 + 2, rows = (area.y1 - area.y0) / 8 + 3;
    if (cols < 13) cols = 13;
    if (cols > w / 8) cols = w / 8;
    if (rows > h / 8) rows = h / 8;
    int centre = cols * 8 > 120 ? w / 2 : CENTRE_X;
    int x0 = centre - cols * 4, y0 = (h - rows * 8) / 2;
    if (x0 + cols * 8 > w) x0 = w - cols * 8;
    clim_desc_box(px, stride, x0, y0, cols, rows);

    Scene s;
    scene_start(&s, id, kind);
    for (int i = 0; i <= t; i++) scene_step(&s);
    /* The art keeps inside the border and above the name. */
    int left = x0 + 8, top = y0 + 8, inner_w = (cols - 2) * 8, inner_h = (rows - 3) * 8;
    c.px = px + top * stride + left;
    c.w = inner_w;
    c.h = inner_h;
    c.ox = (inner_w - (area.x1 - area.x0)) / 2 - area.x0;
    c.oy = (inner_h - (area.y1 - area.y0)) / 2 - area.y0;
    put_scene(&c, &s);

    const char *name = clim_anim_names[kind];
    int text = clim_desc_text_width(name), tx = x0 + (cols * 8 - text) / 2, ty = y0 + (rows - 2) * 8;
    clim_desc_text(px, stride, tx, ty, name);
    arrow(px, stride, tx - 10, ty, -1, colour(0xEEE));
    arrow(px, stride, tx + text + 6, ty, 1, colour(0xEEE));

    if (++t >= length) t = 0;
}
