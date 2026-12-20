#ifndef PSII_MODERN_H
#define PSII_MODERN_H
#include "slots.h"

/* Modern menus. The game still runs its own windows, cursor, and input; the port reads what it shows from RAM and
 * draws a bigger, cleaner version over the picture at the display's resolution (psii/modern_draw.c). Nothing is
 * written to the game. With the setting off, none of this runs and the picture is the game's own.
 *
 * So far: the save slots (Win_SaveSlots, window id $25), which is both Continue on the title and Save in the game. */

void psii_modern_set(int on);
int  psii_modern_on(void);

/* The save slot screen, as the drawer needs it. */
typedef struct {
    int active;              /* the slot window is the top window now */
    float shown;             /* 0..1: fades in and out over a few frames; draw while above 0 */
    int selected;            /* the game's cursor, 0..3 */
    int saving;              /* in the game (a save), not the title (a load) */
    PsiiSlotCard card[4];
} PsiiModernSlots;

/* Once per shown frame, after the game's frame has run. */
void psii_modern_update(void);
const PsiiModernSlots *psii_modern_slots(void);

/* The decision from plain numbers, so a test can call it: the id of the top window, or 0 when none is open. */
#define PSII_WIN_SAVE_SLOTS 0x25
static inline int psii_modern_is_slots(unsigned opened, unsigned top_id) {
    return opened > 0 && top_id == PSII_WIN_SAVE_SLOTS;
}

#endif
