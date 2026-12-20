#ifndef PSII_CHEATS_H
#define PSII_CHEATS_H

/* RAM edits between frames. The game's code is not changed.
 * Each multiplier is 1, 2, 3, 4, or 8. 1 leaves that total untouched.
 * A later cheat is another check inside psii_cheat_apply. */

/* 1 when mult is accepted. Any other value is ignored. */
int  psii_cheat_set_exp(int mult);
int  psii_cheat_set_mst(int mult);
int  psii_cheat_exp(void);
int  psii_cheat_mst(void);

/* Forget the once-per-battle mark. The multipliers stay. */
void psii_cheat_reset(void);

/* Call at the end of a frame, after the picture and the vblank handler. */
void psii_cheat_apply(void);

#endif
