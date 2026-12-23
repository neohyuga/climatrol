#ifndef CLIM_TOUCH_H
#define CLIM_TOUCH_H
#include <stdint.h>

/* Default draw opacity. 0 is invisible, 1 is solid. */
#define CLIM_TOUCH_OPACITY_DEFAULT 0.65f

/* A button rectangle in the same coordinate space as the finger points. */
typedef struct {
    float x, y, w, h;
} ClimTouchRect;

typedef struct {
    ClimTouchRect up, down, left, right;
    ClimTouchRect a, b, c, start;
    int over_picture; /* 1 when the controls sit on the game picture */
} ClimTouchLayout;

typedef struct {
    float x, y;
} ClimTouchPoint;

/* Place a D-pad in the left bar and A/B/C plus Start in the right bar when
 * the window is wider than 320:224 and both bars are at least 96 units.
 * Otherwise the same controls sit on the picture.
 * win_* is the full window. game_* is the picture. One coordinate space. */
void clim_touch_layout(ClimTouchLayout *lay,
                       float win_x, float win_y, float win_w, float win_h,
                       float game_x, float game_y, float game_w, float game_h);

/* Genesis bits under one point. 0 if it misses every button. */
uint8_t clim_touch_hit(const ClimTouchLayout *lay, float x, float y);

/* OR of every point. A finger that has moved is just a new point: the
 * previous button is not held. n <= 0 or a null list is no input. */
uint8_t clim_touch_bits(const ClimTouchLayout *lay, const ClimTouchPoint *pts, int n);

/* Clamp to 0..1. The drawer reads this. */
void clim_touch_set_opacity(float opacity);
float clim_touch_opacity(void);

#endif
