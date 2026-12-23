#include "speed.h"

static int speed = CLIM_SPEED_1X;
static int phase, hidden;
static unsigned long long games;

int clim_speed_get(void) { return speed; }

void clim_speed_set(int s) {
    speed = (s == CLIM_SPEED_2X || s == CLIM_SPEED_4X) ? s : CLIM_SPEED_1X;
    phase = 0;
    hidden = 0;
}

int clim_speed_next(int s) {
    return s == CLIM_SPEED_1X ? CLIM_SPEED_2X : s == CLIM_SPEED_2X ? CLIM_SPEED_4X : CLIM_SPEED_1X;
}

int clim_speed_cycle(void) {
    clim_speed_set(clim_speed_next(speed));
    return speed;
}

int clim_speed_frame_begin(void) {
    games++;
    if (speed == CLIM_SPEED_1X) {
        phase = 0;
        hidden = 0;
        return 0;
    }
    /* the last frame of each group of `speed` is the one shown */
    hidden = ++phase < speed;
    if (!hidden) phase = 0;
    return hidden;
}

int clim_speed_skipping(void) { return hidden; }

unsigned long long clim_speed_game_frames(void) { return games; }
