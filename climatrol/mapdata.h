/* One floor of a dungeon, read from the ROM: which 16 x 16 cells are wall, and what is marked on it. Nothing
 * here reads or writes the running game. */
#ifndef CLIM_MAPDATA_H
#define CLIM_MAPDATA_H

#include <stddef.h>
#include <stdint.h>

/* build/delta-rt/rt_map.c (tools/gen_map.py) */
extern const uint32_t clim_map_levels_at, clim_map_sprites_at, clim_map_exits_at, clim_map_pits_at;
extern const uint32_t clim_map_chests_at, clim_map_names_at, clim_map_chest_count;

#define CLIM_MAP_SIDE   240             /* the most cells a floor is wide or high: 15 x 256 px */
#define CLIM_MAP_MARKS  96
#define CLIM_MAP_FLOORS 16

/* A chest's word in the game's table: an item if the top bit is set (its id in the low byte), else that much
 * meseta, and 0 is garbage. */
#define CLIM_CHEST_ITEM 0x8000

/* WALL is also whatever the party cannot get to; HARM is floor that takes HP. */
enum { CLIM_CELL_WALL, CLIM_CELL_FLOOR, CLIM_CELL_HARM };

enum {
    CLIM_MARK_STAIRS,                   /* to another floor (or place) of the same dungeon */
    CLIM_MARK_EXIT,                     /* out of it */
    CLIM_MARK_PIT,                      /* drops to another floor */
    CLIM_MARK_CHEST,
    CLIM_MARK_DOOR,
    CLIM_MARK_STORY,                    /* someone, or something, of the story */
    CLIM_MARK_EXAMINE,                  /* a panel or a spot that answers when examined */
    CLIM_MARK_KINDS
};

typedef struct {
    uint8_t kind;
    uint8_t pair;                       /* stairs: the same number at both ends, from 1; 0 none */
    int16_t x0, y0, x1, y1;             /* the cells it covers, both ends included */
    int16_t to_level;                   /* stairs, exit, pit: where it leads */
    int16_t to_x, to_y;                 /* and the cell the party arrives on */
    uint16_t flag[2];                   /* chest, door: the RAM byte that says it has been opened (0: none) */
    /* Chest: what the spot gives, in the order the party gets it, each with its flag above. Two where the game
     * puts two chests on one spot; none where the chest is an event of the story and holds no treasure. */
    uint8_t treasures;
    uint8_t number[2];                  /* the chest's number in the game's table */
    uint16_t holds[2];                  /* its word there */
} ClimMark;

typedef struct {
    uint8_t level;
    int w, h;                           /* cells */
    uint8_t *cell;                      /* w * h of CLIM_CELL_*, row by row */
    ClimMark mark[CLIM_MAP_MARKS];
    int marks;
} ClimFloor;

typedef struct {
    ClimFloor floor[CLIM_MAP_FLOORS];   /* lowest first */
    int floors;
} ClimDungeon;

/* Is this level part of a dungeon (the places an Escapipe works)? */
int clim_map_is_dungeon(unsigned level);

/* Every floor of the dungeon `level` is on, with the stairs lettered. 0 if it is not a dungeon or cannot be
 * read. */
int clim_map_load(ClimDungeon *d, const uint8_t *rom, size_t size, unsigned level);
void clim_map_free(ClimDungeon *d);

/* An item's name in the ROM, in the game's script encoding, ended by $C4. NULL if it has none. */
const char *clim_map_item_name(const uint8_t *rom, size_t size, unsigned id);

/* A pair's label: A to Z, then AA, AB and so on. */
void clim_map_label(unsigned pair, char out[3]);

#endif
