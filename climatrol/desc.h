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
/* The battle's animation scripts, a table of word offsets by enemy ID each: standing, attacking, using a
 * technique, and the two kinds of effect those set off. */
extern const uint32_t clim_anim_idle_at, clim_anim_attack_at, clim_anim_tech_at, clim_anim_effect_at,
    clim_anim_cast_at;
extern const char *const clim_anim_names[3];
extern const uint32_t clim_desc_items_at, clim_desc_techs_at, clim_desc_font_at, clim_desc_width_at;
extern const char clim_desc_can_wear[], clim_desc_comma[];
extern const ClimDesc clim_item_desc[128], clim_tech_desc[64];
/* The save-slot window's art address, and the script byte for each ASCII character from 32 (0: none, or a space). */
extern const uint32_t clim_slot_window_art;
extern const uint8_t clim_ascii_glyph[95];

/* Draw onto the game's own 320 x h picture at `px` (rows `stride` pixels apart), if a list item is highlighted.
 * Reads the game's memory only. */
void clim_desc_draw(uint32_t *px, int stride, int w, int h);

/* The game's message window, `cols` x `rows` cells with its border, at pixel x, y. */
void clim_desc_box(uint32_t *px, int stride, int x, int y, int cols, int rows);

/* The width of a string in the box's font, and the string drawn in its ink. */
int clim_desc_text_width(const char *s);
void clim_desc_text(uint32_t *px, int stride, int x, int y, const char *s);

#endif
