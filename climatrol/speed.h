#ifndef CLIM_SPEED_H
#define CLIM_SPEED_H

/* Fast forward: 1x, 2x, or 4x. The game's logic runs that many frames for each one shown, and the sound driver
 * (68000 code in the ROM, run once per frame from the VBlank handler) is skipped on the frames that are not shown,
 * so the music, and the sound effects the driver starts, keep their own time. Only the picture, the game's input
 * and its logic go faster. Not saved: it starts at 1x. */
enum { CLIM_SPEED_1X = 1, CLIM_SPEED_2X = 2, CLIM_SPEED_4X = 4 };

int  clim_speed_get(void);
void clim_speed_set(int speed);          /* anything but 2 or 4 is 1 */
int  clim_speed_cycle(void);             /* 1 -> 2 -> 4 -> 1; returns the new speed */

/* The next speed after `speed` in the cycle. */
int  clim_speed_next(int speed);

/* frame_run, once per game frame: 1 when this frame is not shown (and the sound driver is skipped for it). */
int  clim_speed_frame_begin(void);
/* The sound driver's skip: 1 while a frame that is not shown is running. */
int  clim_speed_skipping(void);

/* Game frames run since the start (shown or not). For the headless front end's report. */
unsigned long long clim_speed_game_frames(void);

#endif
