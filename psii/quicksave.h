#ifndef PSII_QUICKSAVE_H
#define PSII_QUICKSAVE_H

/* Save anywhere: on the map (a town, the field, a dungeon), never in a battle, a building, a window or a scene.
 * A front end calls psii_quicksave_open() from a button (Switch ZR, desktop F5). The four slot cards come up, Up and
 * Down choose, C saves, B cancels. The game's own pad is held at zero until it is let go, so the key that confirmed
 * does not also talk to whoever is in front of the party.
 *
 * The save is the game's own SaveData ($D610), with the map position written first so that Continue brings the party
 * back where it stood (it loads through the Data Memory room, as every save does). */
void psii_quicksave_open(void);
int  psii_quicksave_active(void);
const char *psii_quicksave_banner(void);   /* a line to show for a moment, or NULL */

/* Once a frame, after the front end has read the pad into bus_pad[0]. */
void psii_quicksave_frame(void);

/* 1 when the game is on the map with nothing open. */
int psii_quicksave_allowed(void);

#endif
