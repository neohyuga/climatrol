#ifndef PSII_TOUCH_H
#define PSII_TOUCH_H
#include <stdint.h>

/* Default draw opacity. 0 is invisible, 1 is solid. */
#define PSII_TOUCH_OPACITY_DEFAULT 0.65f

/* A button rectangle in the same coordinate space as the finger points. */
typedef struct {
    float x, y, w, h;
} PsiiTouchRect;

typedef struct {
    PsiiTouchRect up, down, left, right;
    PsiiTouchRect a, b, c, start;
    int over_picture; /* 1 when the controls sit on the game picture */
} PsiiTouchLayout;

typedef struct {
    float x, y;
} PsiiTouchPoint;

/* Place a D-pad in the left bar and A/B/C plus Start in the right bar when
 * the window is wider than 320:224 and both bars are at least 96 units.
 * Otherwise the same controls sit on the picture.
 * win_* is the full window. game_* is the picture. One coordinate space. */
void psii_touch_layout(PsiiTouchLayout *lay,
                       float win_x, float win_y, float win_w, float win_h,
                       float game_x, float game_y, float game_w, float game_h);

/* Genesis bits under one point. 0 if it misses every button. */
uint8_t psii_touch_hit(const PsiiTouchLayout *lay, float x, float y);

/* OR of every point. A finger that has moved is just a new point: the
 * previous button is not held. n <= 0 or a null list is no input. */
uint8_t psii_touch_bits(const PsiiTouchLayout *lay, const PsiiTouchPoint *pts, int n);

/* Clamp to 0..1. The drawer reads this. */
void psii_touch_set_opacity(float opacity);
float psii_touch_opacity(void);

#endif
