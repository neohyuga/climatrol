/* More about the save slot under the cursor, drawn beside the game's slot window: when it was saved, and the
 * party in it with their levels. Reads the save and the game's memory only; the save format is the game's. */
#ifndef CLIM_SLOTINFO_H
#define CLIM_SLOTINFO_H

#include <stdint.h>

/* Draw onto the game's own 320 x h picture at `px` (rows `stride` pixels apart), if the slot window has the cursor. */
void clim_slotinfo_draw(uint32_t *px, int stride, int w, int h);

#endif
