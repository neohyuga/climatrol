/* The dungeon map, drawn over the whole screen while the game goes on behind
 * it without the buttons. It opens on the field menu's Map
 * entry (ext/fieldmap.asm) or a button of the front end's. */
#ifndef CLIM_MAP_H
#define CLIM_MAP_H

#include <stdint.h>

#define CLIM_MAP_PORT 0xA15020u         /* MAP_PORT: a word written here opens the map */

/* Which device's buttons the hint line names. */
enum { CLIM_MAP_KEYS, CLIM_MAP_PAD, CLIM_MAP_PAD_SWAPPED, CLIM_MAP_SWITCH, CLIM_MAP_TOUCH };

/* Where whether to tell what unopened chests hold is kept: beside the save. NULL: not kept. */
void clim_map_bind(const char *sram_path);
/* May a button open the map now: the party is walking about (in a dungeon or not). */
int clim_map_available(void);
/* The same, on a floor that has a map (for a button that is only drawn where it is of use). */
int clim_map_here(void);
/* The map button: open it where it is available, close it if it is up. */
void clim_map_toggle(void);
/* The menu entry's request. */
void clim_map_open(void);
/* Up or down a floor while the map is up. */
void clim_map_floor_step(int step);
void clim_map_hints(int device);
/* Is the map up: the front end's shoulder buttons are then the floor buttons. */
int clim_map_shown(void);
/* Is the game to be held: the map is up, or a button that closed it is still down. */
int clim_map_holding(void);
/* One held frame's buttons (PAD_*, bus.h): C zooms, B closes, A shows or hides what unopened chests hold, the directions move a zoomed map. */
void clim_map_step(uint8_t pad);
/* Draw over a w x h picture (rows `stride` pixels apart). */
void clim_map_draw(uint32_t *px, int stride, int w, int h);
void clim_map_reset(void);

#endif
