# TODO (PSII port)

Things known and not done, newest first. The PSIV half of the project has its own lists in `docs/IDEAS.md`.

## Modern menus
- Only the save slots are done. Still the game's own: the field menu (ITEM, STATE, TECH, STRNG, EQP and their
  sub-windows), shops, the battle menus, the name entry, the Library. Each needs the same treatment: find the
  window id in `Window_draw_cache`, read what it shows from RAM, draw over it.
- Portraits on the save cards (the ROM has them; PSIV's `panels.c` shows how it reads them).
- Tapping a card on a touch screen. Now the game's own cursor does the choosing (D-pad and C).
- The Modern slot screen has no title for Erase; it shows the same cards.

## Widescreen
- In the field, opening the menu turns both bars black (the bars are off whenever a window is open). A
  smoother choice would keep the map in the bars and only dim it, or fade; it was asked for black in towns.
- Buildings (shops, houses) are a centred 320 with a black border. A building that scrolls would not get bars.
- The overworld and dungeons were seen only in passing. Left margin sprites were never exercised: no object was
  left of the camera in the test runs.
- A fan translation build (different code at the hooks) falls back to no sprite widening.

## Fast forward
- Not saved and no launcher setting. A held-key version (hold Tab) like PSIV's is not there.
- A sound effect the game queues twice between two driver runs can be dropped at 4x.

## Saves
- The in-game save window has no room for a date. The Modern slot screen shows it; the Original one does not.
