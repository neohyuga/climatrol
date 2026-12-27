/* More colour detail in the party's battle sprites, seen from behind. The port's own shading, worked out each
 * frame from the pixels and palette the game is showing: no stored art. Reads the game's memory only. */
#ifndef CLIM_BATTLER_H
#define CLIM_BATTLER_H

#include "vdp.h"
#include <stdint.h>

/* The player's setting. Off until set. */
void clim_battler_set(int on);

/* Once per drawn frame, before its lines. */
void clim_battler_frame(void);

/* Note where line `y` shows them. */
void clim_battler_line(const VdpLine *l, int y);

/* After all lines: shade them. `px` is the pixel at screen (0, 0) of the game's 320, `pitch` pixels to a row. */
void clim_battler_draw(uint32_t *px, int pitch);

#endif
