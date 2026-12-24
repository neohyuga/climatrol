/* The Bestiary's picture of an enemy: its first battle frame, read from the ROM and drawn over the finished
 * picture. */
#ifndef CLIM_PICTURE_H
#define CLIM_PICTURE_H

#include <stdint.h>

/* Draw onto the game's own 320 x h picture at `px` (rows `stride` pixels apart), if one is asked for. */
void clim_picture_draw(uint32_t *px, int stride, int w, int h);

#endif
