#ifndef CLIM_CLOUDS_H
#define CLIM_CLOUDS_H

#include "vdp.h"
#include <stdint.h>

/* Clouds drifting overhead on Motavia, outside and in its towns. They go over the map and the sprites and
 * under the game's windows. The picture is made here, from noise: no game art. Presentation only; reads the
 * game's memory. */

#define CLIM_CLOUD_SIZE 512     /* the pattern repeats this often, both ways */

/* Once per drawn frame, before its lines: whether there are clouds, how lit, and where. */
void clim_clouds_frame(void);

/* After line `y` is composed into `row`: tint it. Column i of the line is screen x = i + x0, and goes to
 * row[i]; n columns. Does nothing when this frame has no clouds. */
void clim_clouds_line(const VdpLine *l, int y, uint32_t *row, int x0, int n);

/* The parts a test can call. */
static inline int clim_clouds_place(unsigned level) {       /* LevelID: Motavia, then Paseo to Piata */
    return level == 0 || (level >= 4 && level <= 9);
}
void clim_clouds_make(uint8_t *alpha);                      /* CLIM_CLOUD_SIZE squared, 0 = clear sky */
uint32_t clim_clouds_blend(uint32_t pixel, unsigned alpha, uint32_t color);
/* The cloud colour as dark as the palette: each channel scales with the brightest of the 64 entries. */
uint32_t clim_clouds_lit(const uint16_t *cram);
/* How solid they are in that light, 0..256: they thin as the screen fades, or the last channel left (blue)
 * would make them stand out of a nearly black picture. */
static inline unsigned clim_clouds_strength(uint32_t lit) {
    return ((lit >> 16 & 255u) * 256u / 232u + (lit >> 8 & 255u) * 256u / 238u + (lit & 255u) * 256u / 255u) / 3u;
}

#endif
