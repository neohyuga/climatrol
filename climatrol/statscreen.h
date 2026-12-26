/* The statistics screen (stats.h), a window over the game's picture. It opens on the field menu's Stats entry;
 * B or C closes it. The game runs on behind it, so that its music plays, but is given no buttons. */
#ifndef CLIM_STATSCREEN_H
#define CLIM_STATSCREEN_H

#include <stddef.h>
#include <stdint.h>

void clim_statscreen_open(void);
/* Are the buttons the screen's: it is up, or the button that closed it is still down. */
int clim_statscreen_holding(void);
/* One shown frame's buttons (PAD_*, bus.h). */
void clim_statscreen_step(uint8_t pad);
/* Draw over a w x h picture (rows `stride` pixels apart). */
void clim_statscreen_draw(uint32_t *px, int stride, int w, int h);
void clim_statscreen_reset(void);
/* A time played as hours and minutes. */
void clim_statscreen_time(uint64_t ms, char *out, size_t n);

#endif
