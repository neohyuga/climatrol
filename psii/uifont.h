#ifndef PSII_UIFONT_H
#define PSII_UIFONT_H
#include "sdl_compat.h"

/* The port's own text: Noto Sans baked once at 32 px and drawn scaled (the launcher and the Modern menus). ASCII only. */
int   psii_font_init(SDL_Renderer *ren);                 /* 1 when the font is ready; falls back to SDL's debug text */
float psii_font_width(const char *s, float scale);
void  psii_font_draw(SDL_Renderer *ren, float x, float y, float scale, const char *s, int r, int g, int b, int a);
#define PSII_FONT_PX 32.f

#endif
