# TODO (Climatrol)

Things known and not done, newest first. The PSIV half of the project has its own lists in `docs/IDEAS.md`.

## Bestiary
- The picture is a still (C on the list). The attack animation is next if wanted: the frame order and timing
  are not worked out, and effects drawn apart from the enemy may not be in its frames.
- Mother Brain's colours are one step of the battle's cycle, and Darkside and Firefall use a chosen later
  frame (`climatrol/picture.c`); these three are picked by ID.
- `<save>.kills` does not travel with a copied or imported `.sram`; a `.sram` swapped in under the same name keeps the old counts.
- An enemy put back into its group after dying (a path in the battle code, not tried) would be counted again.

## Save in the field menu
- Checked headless only: town, overworld (on foot and on the Jet Scooter), a multi-floor dungeon (Shure), Dezolis surface and a Dezolis town. Test starting points were made by editing a copy of a save. Other dungeons, the other Algo maps and hardware are untried.
- It writes the position only. The return points (Escapipe, Hinas, Telepipe) stay as the game set them.
- On Dezolis, a save made before any Dezolis Data Memory save shows a Motavian clerk's portrait on Continue. Cosmetic.
- After Continue the followers stand on the leader's tile until the party moves, as after any map load.

## Widescreen
- A field menu keeps the map in the bars and darkens those columns (`RGB * 2 / 5`). The centre 320 is unchanged. Buildings stay a centred 320.
- Left-margin sprites were unit-tested (an object 48 pixels left of the camera stays on a 16:9 frame) and never seen in a run: no object was left of the camera.

## Fast forward
- Not saved and no launcher setting. Hold-Tab was not added; Tab still taps through 1x, 2x, 4x.
- A sound effect the game queues twice between two driver runs can be dropped at 4x. That is left as the game wrote it (`clim_sound_tick`).

## Not run in a window or on a device
- The launcher's mouse input (hover, click, right click back, wheel, `Back (Esc)`) and the `>>` button.
- The APK, AppImage and NRO of stage 2b were built and not launched.
- File-dialog installs, zip unpack, the Android URI copy, and a failed `pthread_create` were not exercised.

## Saves
- `<save>.times` is still written and nothing shows it.
- `tools/checkstock.py` in the retranslation repo does not run on Linux (it calls the assembler by a Windows path).

## Switch
- Profile the game's own time per frame. At 1020 MHz it averages 15.3 ms (worst 19.7) against a 16.7 ms budget, so the port needs the 1785 MHz boost (8.6 ms average) to hold 60 fps and keep the audio fed. Headless desktop is about 0.9 ms, so a profile on hardware or an aarch64 build may show something that is cheap on x86 (the recompiled 68000 blocks, the VDP line renderer, ymfm, the 53267 Hz to 48000 Hz resample). If the work falls near 10 ms at 1020 MHz, the boost can go (battery). Logs: `debug/perf-old.log` (1785 MHz) and `debug/perf.log` (1020 MHz, `noboost` file). An in-between clock (1224 or 1581 MHz) is untried.
- Launcher: built, not yet run on hardware. Touch taps on the launcher use SDL2 finger events (untested); the on-screen game pad is not built. A forwarder NSP so the game opens from the home screen was not built.
