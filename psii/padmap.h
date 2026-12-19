#ifndef PSII_PADMAP_H
#define PSII_PADMAP_H
#include <stdint.h>

/* SDL says a resting stick sits within about 8,000 counts of zero. */
#define PSII_PAD_DEADZONE 8000

/* One gamepad's buttons and left stick, already read out of SDL.
 * axis_y is negative when the stick is pushed up. */
typedef struct {
    int west, south, east, start;
    int up, down, left, right;
    int axis_x, axis_y;
} PsiiPad;

/* Genesis bits. West/south/east are A/B/C, the same places as Z/X/C. */
uint8_t psii_map_pad(const PsiiPad *pad);

#endif
