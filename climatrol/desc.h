/* Item and technique descriptions, drawn over the finished picture while a list has the cursor on one. */
#ifndef CLIM_DESC_H
#define CLIM_DESC_H

#include <stdint.h>

typedef struct {
    const char *line[2];    /* the game's script encoding (0 is a space), ended by $C4 */
    uint8_t who;            /* equipment with no second line: the characters who can wear it, a bit each */
} ClimDesc;

/* build/delta-rt/rt_desc.c (tools/gen_desc.py) */
extern const uint32_t clim_enemy_data_at, clim_brain_body_at, clim_brain_water_at;
extern const uint32_t clim_desc_items_at, clim_desc_techs_at, clim_desc_font_at, clim_desc_width_at;
extern const char clim_desc_can_wear[], clim_desc_comma[];
extern const ClimDesc clim_item_desc[128], clim_tech_desc[64];

/* Draw onto the game's own 320 x h picture at `px` (rows `stride` pixels apart), if a list item is highlighted.
 * Reads the game's memory only. */
void clim_desc_draw(uint32_t *px, int stride, int w, int h);

/* The game's message window, `cols` x `rows` cells with its border, at pixel x, y. */
void clim_desc_box(uint32_t *px, int stride, int x, int y, int cols, int rows);

#endif
