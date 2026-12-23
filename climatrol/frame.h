#ifndef CLIM_FRAME_H
#define CLIM_FRAME_H
#include <stdint.h>
#include "vdp.h"

extern uint32_t frame_pixels[VDP_MAX_W * VDP_MAX_H];
extern uint64_t frame_count;

/* Front end: show the frame, read input into bus_pad[], pace to 60 Hz. */
void platform_frame(const uint32_t *pixels, int width, int height);

void frame_run(void);
#endif
