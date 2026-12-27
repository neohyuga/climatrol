/* PROTOTYPE: more colour detail in Rolf's battle sprite, seen from behind. The port's own shading, worked out
 * each frame from the pixels and palette the game is showing: no stored art. Reads the game's memory only.
 * Off unless the environment has CLIM_ROLF_PROTOTYPE=1. */
#ifndef CLIM_BATTLER_H
#define CLIM_BATTLER_H

#include "vdp.h"
#include <stdint.h>

/* Once per drawn frame, before its lines. */
void clim_battler_frame(void);

/* Note where line `y` shows him. */
void clim_battler_line(const VdpLine *l, int y);

/* After all lines: shade him. `px` is the pixel at screen (0, 0) of the game's 320, `pitch` pixels to a row. */
void clim_battler_draw(uint32_t *px, int pitch);

#endif
