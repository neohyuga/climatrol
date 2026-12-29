# TODO (Climatrol)

Things known and not done, newest first. The PSIV half of the project has its own lists in `docs/IDEAS.md`.

## Asked for by the owner (2026-12-25)
- A Load entry in the in-game menu beside Save, so a save can be loaded from anywhere.
- Change the music pack from within the game.
- Show the hours and minutes played in each save's details and on a new stats screen.
- A stats screen with: hours and minutes played; battles entered, won, retreated from and lost (game over); steps (a move of one tile in any direction counts as 1); MST gathered.
- A dungeon map. It opens on the whole screen, zoomed out so the full map fits; a button zooms in, and the directions then move the map; other buttons go to the other floors of the same dungeon. Stairs, chests and places of interest (story things, such as the body with the key and the letter in the first dungeon) are highlighted to be easy to see, a legend says what each mark is, and stairs are labelled so the same staircase can be told on another floor.
- What the chests contain, in the map view (added 2026-12-26; `docs/handoff/handoff-stage17.md`).
- A bundled tool that converts a music pack: point it at a folder with the 23 files and it renames them and converts them (MP3 or another format) to WAV. On any error, unsupported format or file it cannot match to one of the 23 songs, it stops and says what was wrong.

## Asked for by the owner (2026-12-26)
- Redo the launcher's art with more colours and less dithering (`docs/handoff/handoff-stage19.md`).

Built 2026-12-26, tested by the owner: the launcher's art, title and icon.

Built 2026-12-26: chest contents on the map (the owner saw it and approved it; device not recorded).

Built 2026-12-26: the music pack converter (`climatrol/convert.c`). The owner converted the Curated and Concept
Apotheotic folders from the launcher and both played in game (2026-12-26). 
Built 2026-12-26, tested by the owner (they work): archives. **Add music from a file...** (zip, 7z, rar, wav) and
**Add music from a folder...**, as the owner chose; libarchive, built in with zlib and liblzma only.
- An archive of only WAVs named for their songs goes in as it is (partial allowed); anything else needs all 23.
- Checked with tone zips and 7z files and the launcher offscreen. RAR only with libarchive's own test files: no
  audio RAR was made. Android keeps its old import, still replacing a same-named pack without asking.
- Owner's choices: a launcher row and `--convert-music PATH`; AppImage only; built-in WAV, MP3, FLAC, Ogg Vorbis;
  match by number, then title; all 23 required; installed under the folder's name, asking before replacing; carry
  loop points over; lower a long song to 32 kHz.
- Checked with tones: the four formats, each failure, replace, a long song, the launcher row (offscreen, with the
  folder dialog faked).
- Zipping a converted pack for **Add music...** can hit that importer's caps (16 MiB a file, 64 MiB in all).

Tested by the owner: location in save details, hours played, stats screen, dungeon map,
change music pack in game, Load in the menu (2026-12-26). Order asked for, first to last: dungeon map, hours played, stats screen (those two together), change music pack in game, Load in the menu, chest contents on the map, music pack converter.

## Asked for by the owner (2026-12-27), in order of priority
The order was proposed by Claude. All six are done, and v0.4.0 is released.
1. Done (2026-12-27): widescreen polish. The sides no longer show the map beside a black screen going into or out of
   a shop, and a menu no longer dims them.
2. Done (2026-12-27): clouds overhead on Motavia, outside and in towns (`climatrol/clouds.c`). No off switch.
   The owner tested 1 and 2 on the ROG Ally X: they work, and the clouds are nicely subtle. On Android and Switch
   the owner tested the clouds, the widescreen fix and Battle sprite detail (2026-12-28): they work.
3. Done (2026-12-27): more colour detail in Rolf's battle sprite, seen from behind (`climatrol/battler.c`).
4. Done (2026-12-27): the field menu's MST window shows its whole frame, one cell further left.
5. Done (2026-12-27): the same colour detail for all eight characters' battle sprites. Off by default: "Battle
   sprite detail" in the launcher's Settings. Not checked: using an item, the hit flash on its own.
6. Done (2026-12-27): docs. Features, technical notes, `docs/TESTERS.md` (now Climatrol's own) and screenshots.

v0.4.0 released (2026-12-27): tag `v0.4.0` on `e23b5b8`, a pre-release on neohyuga/climatrol, source only.

## Asked for by the owner (2026-12-29)
`docs/handoff/handoff-stage25.md`.
1. Done (2026-12-29): on the Jet Scooter the old song kept playing after a battle or a load. The scooter's sound
   overwrote the field music in the one-byte queue; it now waits for the music to start (`scooter_music`).
   Checked headless; not yet heard on a device.
2. Done (2026-12-29): battles on the Jet Scooter have an open-water background. Seen in headless shots at 4:3,
   16:9 and 21:9.

## Since v0.4.0 (2026-12-28)
- Done: widescreen keeps the sides while a text box is printing. The title demo's story boxes blacked them until
  the script ended. The owner tested it on Android (21:9) and a Linux PC (16:9). The owner had also tested NPC
  conversations in widescreen (2026-12-29).
- Done: the launcher shows the release version, "+N" for N commits after its tag, in place of the commit hash.
- Done: turning widescreen off on a field screen (L on the Switch, or Settings) left the picture off centre with
  the right side cut. The bug was older than today. The owner saw it on the Switch and tested the fix there with L.
- `v0.4.0+4` was installed on the Ally X; `v0.4.1+2` since 2026-12-29.

## ROG Ally X test (2026-12-26 or 27, owner)
- Works from Steam Game Mode: the launcher, widescreen and integer scale, loading from the title screen and the field
  menu, 16:9, Stats, Bestiary, changing music, quitting with SELECT+START, battles and their backgrounds.

## Android test (2026-12-26, owner; device not recorded)
- Works: the Curated pack (copied in with adb), switching music from the field menu (keeps the place in the song), Load from the field and a town.
- Looks good: the launcher at 16:9 and 21:9, battle backgrounds at 21:9, the Stats screen, the Bestiary.
- The music choice persists after a restart, and saves show their details.
- The dungeon map, the chest list and all touch controls work (tested later the same day).

## Switch test (2026-12-26, owner)
- Works: the launcher, music packs (copied to mods/music), switching in the field menu, the choice persisting, battles and their backgrounds, Stats, Bestiary, save, load, save details, the dungeon map (zoom, floors, chest numbers, show/hide).

## Load in the field menu
- Owner's choices (2026-12-26): its own row above Save, with the meseta window moved under the party panel to make room; "are you sure" after the slot; arrive as Continue does; field only.
- Checked headless, from copies of a save: empty slot, No, B, loading into a dungeon, a town and the overworld, then walking and saving again; stats reload with the slot. The Jet Scooter only with its flag forced (same picture as Continue); riding after a load is untried.
- The owner tested it (2026-12-26; device not recorded).

## Statistics
- Owner's choices: a Stats row in the field menu; MST counts battle rewards only; time is real time (fast forward
  counts once; map and menus count, the quit question and a backgrounded app do not); Jet Scooter tiles are steps;
  after a game over only the loss is kept.
- So a loss is not among that slot's battles entered: entered can be less than won + retreated + lost.
- Nei's fall to Neifirst is a battle entered, not lost. Not played through; nor were the other scripted fights,
  a SHINB escape or steps on the Jet Scooter.
- On the desktop, time stops while the window is minimised or does not have the keyboard focus.
- Checked headless: the slot window, the menu row, the screen, a win, a retreat, walking, saving and a game over.

## Dungeon map
- Since 2026-12-25 the game goes on behind the map with the buttons blocked, so the music plays. A battle that starts under it closes it. Checked headless in Nido (menu row, sound, close, a forced battle). The owner tested the AppImage (2026-12-25): Save one press up, music with the map open, no presses passing through to the game.
- Field menu order since 2026-12-25: Map, Bestiary, Stats, Save after Macro (the owner asked for Save last).
- Owner's choices: top face button (Y; X on the Switch), M, MAP on touch and a Map row in the field menu; confirm zooms, shoulders (PgUp/PgDn) change floor, cancel closes; everything shows from the start.
- Checked headless: Nido (menu row, button, zoom, floors, walking through stairs B), a few other dungeons by setting the level, Paseo's "no map" note, 4:3 to 21:9. `clim_map_test` reads every dungeon and pairs every staircase.
- The owner tested the map, changing floors, zoom, and opened and unopened chests (2026-12-25; device not recorded).
- Dams and the Control Tower have dozens of staircases, lettered up to BQ; crowded until zoomed in.
- Story marks stay after the event is over. The legend says "Story" and "Examine", not what each one is.
- The menu row is the `field_map` option in the submodule `disasm/ps2-retranslation`.

## Chest contents on the map
- Owner's choices (2026-12-26): a numbered list in the panel; unopened chests hidden until switched on; opened ones tell what was in them; small numbers on the map, the size of the stair tags.
- Numbers run top to bottom, then left to right, and restart on each floor. They are not the game's chest numbers.
- All 80 treasures on the dungeon maps were compared, headless, with what the game's own chest code hands out.
- The owner tested the chest list on the Switch (2026-12-26); it works on Android, with touch, too. The gamepad names in the hint line come from reading the input code.
- `<save>.map` keeps the show/hide choice.

## Music packs
- The muting missed the channels a track drives in the sound driver's chord mode, stopped during a song's load and
  ran out before the game's own fade. Fixed; the owner tested it and heard no extra sounds (2026-12-25). With a silent pack what is left is sound
  effects and clicks of a few milliseconds at some song changes. A faded file now cuts after about 0.1 s, while
  the game's own fade is longer.

- In game: a Music row in the field menu, above Save (field only). Owner's choices: the new pack carries on from the same
  time into the song; remembered as the launcher's setting. Checked headless with test packs and a copy of a save.
  The owner switched between Off and three packs (2026-12-26): it switches fine; the place in the song is a little off
  (the recordings differ, and there may be a small delay), which the owner accepts. No need to work on it.
  The choice persists on the Switch and Android (owner, 2026-12-26). Not checked: saving it on the desktop.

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
- Checked headless: town, overworld (on foot and on the Jet Scooter), a multi-floor dungeon (Shure), Dezolis surface and a Dezolis town, from edited copies of a save. On the Switch, saving in a town and on the field passed. The owner has saved inside a dungeon on the Switch (2026-12-29). The owner saved and loaded on the Jet Scooter (2026-12-29): it works, apart from the music (see above). The other dungeons and Algo maps are untried anywhere.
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
- File-dialog installs, zip unpack, the Android URI copy, and a failed `pthread_create` were not exercised.

## Saves
- `tools/checkstock.py` in the retranslation repo does not run on Linux (it calls the assembler by a Windows path).
