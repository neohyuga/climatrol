/* The launcher font for the Switch build: Noto Sans (OFL) linked into the .nro, so no file has to sit on the SD card. */
#include "sdl_compat.h"

#include <stdlib.h>
#include <string.h>

#ifndef CLIM_FONT_TTF
#error "CLIM_FONT_TTF must be the path of NotoSans-Regular.ttf"
#endif

__asm__(".section .rodata\n"
        ".balign 4\n"
        ".global clim_font_ttf_start\n"
        "clim_font_ttf_start:\n"
        ".incbin \"" CLIM_FONT_TTF "\"\n"
        ".global clim_font_ttf_end\n"
        "clim_font_ttf_end:\n"
        ".previous\n");

extern const unsigned char clim_font_ttf_start[], clim_font_ttf_end[];

void *clim_switch_font_copy(size_t *n) {
    size_t len = (size_t)(clim_font_ttf_end - clim_font_ttf_start);
    void *b = malloc(len);
    if (!b) return NULL;
    memcpy(b, clim_font_ttf_start, len);
    *n = len;
    return b;
}
