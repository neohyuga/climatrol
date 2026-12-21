/* The launcher font for the Switch build: Noto Sans (OFL) linked into the .nro, so no file has to sit on the SD card. */
#include "sdl_compat.h"

#include <stdlib.h>
#include <string.h>

#ifndef PSII_FONT_TTF
#error "PSII_FONT_TTF must be the path of NotoSans-Regular.ttf"
#endif

__asm__(".section .rodata\n"
        ".balign 4\n"
        ".global psii_font_ttf_start\n"
        "psii_font_ttf_start:\n"
        ".incbin \"" PSII_FONT_TTF "\"\n"
        ".global psii_font_ttf_end\n"
        "psii_font_ttf_end:\n"
        ".previous\n");

extern const unsigned char psii_font_ttf_start[], psii_font_ttf_end[];

void *psii_switch_font_copy(size_t *n) {
    size_t len = (size_t)(psii_font_ttf_end - psii_font_ttf_start);
    void *b = malloc(len);
    if (!b) return NULL;
    memcpy(b, psii_font_ttf_start, len);
    *n = len;
    return b;
}
