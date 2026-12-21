#ifndef PSII_MODERN_DRAW_H
#define PSII_MODERN_DRAW_H
#include "sdl_compat.h"

/* Draw the Modern menus over the game's picture. `game` is the picture's rectangle in output pixels, and the
 * renderer must be in output pixels (no logical presentation) with blending allowed. Draws nothing when no Modern
 * menu is up. */
void psii_modern_draw(SDL_Renderer *ren, const SDL_FRect *game);

#endif
