#include "speed.h"

static int speed = PSII_SPEED_1X;
static int phase, hidden;
static unsigned long long games;

int psii_speed_get(void) { return speed; }

void psii_speed_set(int s) {
    speed = (s == PSII_SPEED_2X || s == PSII_SPEED_4X) ? s : PSII_SPEED_1X;
    phase = 0;
    hidden = 0;
}

int psii_speed_next(int s) {
    return s == PSII_SPEED_1X ? PSII_SPEED_2X : s == PSII_SPEED_2X ? PSII_SPEED_4X : PSII_SPEED_1X;
}

int psii_speed_cycle(void) {
    psii_speed_set(psii_speed_next(speed));
    return speed;
}

int psii_speed_frame_begin(void) {
    games++;
    if (speed == PSII_SPEED_1X) {
        phase = 0;
        hidden = 0;
        return 0;
    }
    /* the last frame of each group of `speed` is the one shown */
    hidden = ++phase < speed;
    if (!hidden) phase = 0;
    return hidden;
}

int psii_speed_skipping(void) { return hidden; }

unsigned long long psii_speed_game_frames(void) { return games; }
