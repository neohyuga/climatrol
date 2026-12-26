/* The music pack screen, a window over the game's picture. It opens on the field menu's Music entry. Up and down
 * move, A or C chooses (the current song carries on in the chosen pack), B closes. The game runs on behind it,
 * so that its music plays, but is given no buttons. */
#ifndef CLIM_MUSICSCREEN_H
#define CLIM_MUSICSCREEN_H

#include <stddef.h>
#include <stdint.h>

#define CLIM_MUSIC_PORT 0xA1502Cu       /* a word written here opens the screen */

void clim_musicscreen_open(void);
/* Are the buttons the screen's: it is up, or the button that closed it is still down. */
int clim_musicscreen_holding(void);
/* One shown frame's buttons (PAD_*, bus.h). */
void clim_musicscreen_step(uint8_t pad);
/* Draw over a w x h picture (rows `stride` pixels apart). */
void clim_musicscreen_draw(uint32_t *px, int stride, int w, int h);
void clim_musicscreen_reset(void);
/* 1 once after a choice, for the platform to remember: the pack's name, or "" for Off. */
int clim_musicscreen_take(char *name, size_t n);

#endif
