#ifndef CLIM_WIDEMAP_H
#define CLIM_WIDEMAP_H
#include <stdint.h>

/* Widescreen margins in the field: the tile the game would have drawn there.
 *
 * Phantasy Star II only streams a 320-pixel view of its map into the VDP planes (one chunk
 * column when the camera crosses a 32-pixel line; see loc_8E80 / loc_8E92 in
 * ps2.asm), so beyond that the name table is stale. This reads the map layout
 * and chunk table in RAM instead, the way loc_8F70 and loc_8F2E do.
 *
 * ram is the 64 KB work RAM ($FFFF0000). plane: 0 = A (foreground), 1 = B.
 * x, y: screen pixel (x outside 0..319). px, py: the plane pixel the VDP drew there (its scroll). Returns a name-table word, -1 to use
 * the plane as it is (fixed 512x256 maps, background that does not scroll), or
 * -2 for the backdrop (beyond the edge of a map that does not wrap). */
int clim_widemap_entry_for(const uint8_t *ram, int plane, int x, int y, int px, int py);

/* The vdp_margin_entry hook, reading m68k_ram. */
int clim_widemap_entry(int plane, int x, int y, int px, int py);

#endif
