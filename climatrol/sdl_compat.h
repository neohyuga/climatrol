#ifndef CLIM_SDL_COMPAT_H
#define CLIM_SDL_COMPAT_H
/* The launcher and the Modern menus are written against SDL3. The Switch build has only SDL2 (SDL3's Switch port
 * is not public), so CLIM_SWITCH pulls in a thin map of the few names those files use. */
#ifdef CLIM_SWITCH
#include "sdl3_on_sdl2.h"
#define CLIM_KEY_SCANCODE(e) ((e).key.keysym.scancode)
#else
#include <SDL3/SDL.h>
#define CLIM_KEY_SCANCODE(e) ((e).key.scancode)
#endif
#endif
