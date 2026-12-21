# TODO (PSII port)

Things known and not done, newest first. The PSIV half of the project has its own lists in `docs/IDEAS.md`.

## Save anywhere
- `psii/quicksave.c`: ZR on the Switch, F5 or the left shoulder on desktop. Allowed on the map only (game mode $0C, no window, script, cutscene or interaction). It calls the game's own SaveData ($D610) after writing the current tile into the map-position words the scene exits read, and puts them back. Tried in Paseo: saved to slot 2, Continue, slot 2, and the party stood where it was saved (headless). Not tried: the overworld, a dungeon, the jet scooter, a vehicle, the Algo and Dezolis maps, a save over a slot that has a translation save.
- It writes slots 1 to 4 like any save. Loading goes through the Data Memory room as always.

## Modern menus
- The field menu is drawn over the picture: the five-row menu, the character list, and an item list. Strength, techniques, equip, state, and order were not shot.
- Battle menus were looked at (forced with `psii_headless_modern --battle FRAME[:FORMATION]`, which pokes the game mode, for pictures only): the command bar (Left and Right, drawn as a row of buttons), the tech list and the item list sit in a compact panel at the right, above the status bar, with the scene dimmed. The game's own list window stays visible beside it. Not shot: enemy target (a single group opens no window), Fight/Strategy, tech and item "used" lines, a vehicle battle.
- Shops and the clinic are the game's own windows (they looked worse redrawn).
- Name entry (`$24`) and the Library (`$26`) stay the game's own windows. House, profile, regroup, and tower windows do too.
- A tap on a save card queues D-pad edges and then C. It is wired for a finger and a real mouse button, and it was not tried in a window.
- Portraits and the Erase / Save / Load title are on the slot cards.

## Widescreen
- A field menu keeps the map in the bars and darkens those columns (`RGB * 2 / 5`). The centre 320 is unchanged. Buildings stay a centred 320.
- Left-margin sprites were unit-tested (an object 48 pixels left of the camera stays on a 16:9 frame) and never seen in a run: no object was left of the camera.
- A fan translation whose bytes at the cull hooks do not match falls back to the game's own culling. Left as a note until a real patch needs it.

## Fast forward
- Not saved and no launcher setting. Hold-Tab was not added; Tab still taps through 1x, 2x, 4x.
- A sound effect the game queues twice between two driver runs can be dropped at 4x. That is left as the game wrote it (`psii_sound_tick`).

## Not run in a window or on a device
- The SDL window: launcher mouse (hover, click, right click back, wheel, `Back (Esc)`), Mods, Saves, Display > Menus, the `>>` button.
- The stage 9 APK and AppImage were not rebuilt for stages 10 or 11 and were never launched. An Android configure was not run.
- File-dialog installs, zip unpack, the Android URI copy, and a failed `pthread_create` were not exercised.
- No published translation patch was applied. The proof is still the synthetic IPS.

## Saves
- The in-game save window has no room for a date. The Modern slot screen shows it; the Original one does not. This save's cards read `no date`.

## Switch
- Profile the game's own time per frame. At 1020 MHz it averages 15.3 ms (worst 19.7) against a 16.7 ms budget, so the port needs the 1785 MHz boost (8.6 ms average) to hold 60 fps and keep the audio fed. Headless desktop is about 0.9 ms, so a profile on hardware or an aarch64 build may show something that is cheap on x86 (the recompiled 68000 blocks, the VDP line renderer, ymfm, the 53267 Hz to 48000 Hz resample). If the work falls near 10 ms at 1020 MHz, the boost can go (battery). Logs: `debug/perf-old.log` (1785 MHz) and `debug/perf.log` (1020 MHz, `noboost` file). An in-between clock (1224 or 1581 MHz) is untried.
- Launcher and Modern menus: built, not yet run on hardware. Check perf.log with menus open. Touch taps on the launcher use SDL2 finger events (untested); the on-screen game pad is not built. A forwarder NSP so the game opens from the home screen was not built.
