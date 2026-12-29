/* The port's battle backgrounds: drawn in place of the stock floor grid and the empty sky above it, wherever
 * there are random battles. Everything the game puts on the screen stays in front. Reads the game's memory
 * only. */
#ifndef CLIM_BACKDROP_INCLUDED
#define CLIM_BACKDROP_INCLUDED

#include "vdp.h"
#include <stdint.h>

#define CLIM_BACKDROP_W 576          /* the widest frame; the game's 320 are its middle */
#define CLIM_BACKDROP_H 224

typedef struct {
    const uint8_t *px;               /* CLIM_BACKDROP_W x CLIM_BACKDROP_H indices */
    const uint32_t *pal;             /* 0x00RRGGBB */
    int colors;                      /* entries in pal */
} ClimBackdrop;

/* The pictures, by place. tools/make_backdrops.py names them the same, in lower case. */
enum {
    CLIM_BACKDROP_MOTAVIA, CLIM_BACKDROP_WATER, CLIM_BACKDROP_DEZOLIS,
    CLIM_BACKDROP_TOWER, CLIM_BACKDROP_RORON,
    CLIM_BACKDROP_DAM_YELLOW, CLIM_BACKDROP_DAM_RED, CLIM_BACKDROP_DAM_BLUE, CLIM_BACKDROP_DAM_GREEN,
    CLIM_BACKDROP_BIOLAB, CLIM_BACKDROP_CLIMATROL, CLIM_BACKDROP_CONTROL,
    CLIM_BACKDROP_CREVICE, CLIM_BACKDROP_UZO, CLIM_BACKDROP_UNDERWATER, CLIM_BACKDROP_TUBE,
    CLIM_BACKDROP_SKURE, CLIM_BACKDROP_GAIRA,
    CLIM_BACKDROP_NAVAL, CLIM_BACKDROP_MENOBE, CLIM_BACKDROP_IKUTO, CLIM_BACKDROP_GUARON,
    CLIM_BACKDROPS
};

/* build/delta-rt/rt_backdrop.c (tools/make_backdrops.py, run by tools/build_edition.py) */
extern const ClimBackdrop clim_backdrops[CLIM_BACKDROPS];

/* Choose this frame's picture, before its lines are drawn. */
void clim_backdrop_frame(void);

/* After line `y` is composed: `row` is the output line, `out_w` pixels, with the game's picture from column
 * `xoff`. Does nothing outside a battle that has a picture. */
void clim_backdrop_line(const VdpLine *l, int y, uint32_t *row, int out_w, int xoff);

#endif
