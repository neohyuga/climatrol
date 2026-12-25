# TODO (Climatrol)

Things known and not done, newest first. The PSIV half of the project has its own lists in `docs/IDEAS.md`.

## Asked for by the owner (2026-12-25)
- Load screen: in each save's details show where it was saved: the town or dungeon's name and, where it applies, the floor.
- A Load entry in the in-game menu beside Save, so a save can be loaded from anywhere.
- Change the music pack from within the game.
- Show the hours and minutes played in each save's details and on a new stats screen.
- A stats screen with: hours and minutes played; battles entered, won, retreated from and lost (game over); steps (a move of one tile in any direction counts as 1); MST gathered.
- A dungeon map. It opens on the whole screen, zoomed out so the full map fits; a button zooms in, and the directions then move the map; other buttons go to the other floors of the same dungeon. Stairs, chests and places of interest (story things, such as the body with the key and the letter in the first dungeon) are highlighted to be easy to see, a legend says what each mark is, and stairs are labelled so the same staircase can be told on another floor.
- A bundled tool that converts a music pack: point it at a folder with the 23 files and it renames them and converts them (MP3 or another format) to WAV. On any error, unsupported format or file it cannot match to one of the 23 songs, it stops and says what was wrong.

Order asked for, first to last: location in save details, dungeon map, hours played, stats screen (those two together), change music pack in game, Load in the menu, music pack converter.

## Music packs
- With a pack of silent files a faint smooth signal remains in the recording (about -38 dBFS RMS in the field and menus). Not identified: it may be chip music getting through the muting, or the chip's own noise floor. Sound effects were fixed on 2026-12-25 (the muting also silenced the three effect tracks), and the owner confirmed them by ear.

## Battle backgrounds
- One picture per style of place, 21 in all (`tools/make_backdrops.py`; the map-to-picture table is in `climatrol/backdrop.c`). Checked headless with forced battles, setting the level on a town save: not in real random encounters, in a technique's effects, or on a device.
- Roron, the four dams, the labs, Climatrol and the Control Tower share the Shure/Nido layout in other colours with other wall fittings; the four Dezolis dungeons share one layout too. Any of them can be given a picture of its own.
- A scripted fight uses the picture of the map it happens on (Dark Force gets Guaron's on a forced test; where the game really stages it was not checked).
- No setting turns them off.

## Quit question
- Checked in a window (virtual X display) with keys and SIGTERM. Not tried: a gamepad, mouse, touch, a real window-close button, the Switch, Android.

## Save slot window
- A date is shown only for slots written since `<save>.times` existed beside that save; a copied `.sram` alone has none.

## Bestiary
- Mother Brain's record has no colours of its own: her picture uses one step of the battle's colour cycle
  (`climatrol/picture.c`).
- `<save>.kills` does not travel with a copied or imported `.sram`; a `.sram` swapped in under the same name keeps the old counts.
- An enemy put back into its group after dying (a path in the battle code, not tried) would be counted again.

## Save in the field menu
- Checked headless: town, overworld (on foot and on the Jet Scooter), a multi-floor dungeon (Shure), Dezolis surface and a Dezolis town, from edited copies of a save. On the Switch, saving in a town and on the field passed. Dungeons and the Jet Scooter are untried on hardware, and the other dungeons and Algo maps are untried anywhere.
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
- The redrawn launcher has not been run on the Switch or Android.
- The ROG Ally X install (AppImage in Steam) has not been launched from Game Mode.
- The launcher's mouse input (hover, click, right click back, wheel, `Back (Esc)`) and the `>>` button.
- File-dialog installs, zip unpack, the Android URI copy, and a failed `pthread_create` were not exercised.

## Saves
- `tools/checkstock.py` in the retranslation repo does not run on Linux (it calls the assembler by a Windows path).

## Switch
- Profile the game's own time per frame. At 1020 MHz it averages 15.3 ms (worst 19.7) against a 16.7 ms budget, so the port needs the 1785 MHz boost (8.6 ms average) to hold 60 fps and keep the audio fed. Headless desktop is about 0.9 ms, so a profile on hardware or an aarch64 build may show something that is cheap on x86 (the recompiled 68000 blocks, the VDP line renderer, ymfm, the 53267 Hz to 48000 Hz resample). If the work falls near 10 ms at 1020 MHz, the boost can go (battery). Logs: `debug/perf-old.log` (1785 MHz) and `debug/perf.log` (1020 MHz, `noboost` file). An in-between clock (1224 or 1581 MHz) is untried.
- The on-screen game pad is not built.
- A forwarder NSP, so the game opens from the home screen, is not built.
