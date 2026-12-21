#ifndef PSII_SDL3_ON_SDL2_H
#define PSII_SDL3_ON_SDL2_H
/* SDL3 names over SDL2 2.28, only the ones launcher.c, modern_draw.c and uifont.c use. Switch build only. */
#include <SDL.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct SDL_Gamepad SDL_Gamepad;       /* never opened: the Switch front end reads libnx */
typedef Uint32 SDL_MouseID;

/* The embedded Noto Sans (font_switch.c). A malloc'd copy for the caller to free, or NULL. */
void *psii_switch_font_copy(size_t *n);

/* events */
#define SDL_EVENT_QUIT SDL_QUIT
#define SDL_EVENT_KEY_DOWN SDL_KEYDOWN
#define SDL_EVENT_MOUSE_MOTION SDL_MOUSEMOTION
#define SDL_EVENT_MOUSE_BUTTON_DOWN SDL_MOUSEBUTTONDOWN
#define SDL_EVENT_MOUSE_WHEEL SDL_MOUSEWHEEL
#define SDL_EVENT_FINGER_DOWN SDL_FINGERDOWN
#define SDL_EVENT_FINGER_MOTION SDL_FINGERMOTION
#define SDL_EVENT_FINGER_UP SDL_FINGERUP
#define SDL_EVENT_FINGER_CANCELED SDL_FINGERUP    /* SDL2 has no cancel */

/* drawing */
#define SDL_SCALEMODE_LINEAR SDL_ScaleModeLinear
#define SDL_SCALEMODE_NEAREST SDL_ScaleModeNearest
#define SDL_LOGICAL_PRESENTATION_DISABLED 0
#define SDL_SetRenderLogicalPresentation(r, w, h, m) SDL_RenderSetLogicalSize((r), 0, 0)
#define SDL_SetRenderScale(r, x, y) SDL_RenderSetScale((r), (x), (y))
#define SDL_RenderFillRect SDL_RenderFillRectF        /* the launcher only fills SDL_FRect */
#define SDL_RenderDebugText(r, x, y, s) ((void)0)     /* the font is embedded, so the fallback never runs */

static inline bool psii_sdl2_output_size(SDL_Renderer *r, int *w, int *h) {
    return SDL_GetRendererOutputSize(r, w, h) == 0;
}
#define SDL_GetRenderOutputSize(r, w, h) psii_sdl2_output_size((r), (w), (h))

static inline bool SDL_RenderTexture(SDL_Renderer *r, SDL_Texture *t, const SDL_FRect *src, const SDL_FRect *dst) {
    SDL_Rect s;
    if (src) { s.x = (int)src->x; s.y = (int)src->y; s.w = (int)src->w; s.h = (int)src->h; }
    return SDL_RenderCopyF(r, t, src ? &s : NULL, dst) == 0;
}

/* surfaces */
#define SDL_CreateSurface(w, h, fmt) SDL_CreateRGBSurfaceWithFormat(0, (w), (h), 32, (fmt))
#define SDL_DestroySurface SDL_FreeSurface
#define SDL_LockSurface(s) (SDL_LockSurface(s) == 0)  /* SDL3 returns true on success */

/* window: no safe area on a console */
#define SDL_GetWindowSize(w, a, b) (SDL_GetWindowSize((w), (a), (b)), 1)
#define SDL_GetWindowSafeArea(w, rc) 0

/* Fingers arrive as 0..1 in SDL2. The launcher draws in output pixels (no logical size), so scale them. */
static inline bool psii_sdl2_event_coords(SDL_Renderer *r, SDL_Event *e) {
    if (e->type == SDL_FINGERDOWN || e->type == SDL_FINGERMOTION || e->type == SDL_FINGERUP) {
        int w = 0, h = 0;
        if (SDL_GetRendererOutputSize(r, &w, &h) != 0) return false;
        e->tfinger.x *= (float)w;
        e->tfinger.y *= (float)h;
    }
    return true;
}
#define SDL_ConvertEventToRenderCoordinates(r, e) psii_sdl2_event_coords((r), (e))

#endif
