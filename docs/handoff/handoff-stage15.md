# Handoff, stage 15: change the music pack from within the game

Written 2026-12-25. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

One item from `TODO.md`. The owner's words:

- "Change the music pack from within the game."

Only this. "Load in the menu" and the pack converter are later items.

## Decide with the owner first

- Where the choice lives: the game's Start (Options) window, a field-menu row, or a screen the port draws from a
  button. The field menu has nine rows now and Save must stay last (the owner's choice); check that a tenth fits
  above the MST window. Options is already long too.
- Whether the new pack starts at once, restarting the current song, or at the next song change.
- Whether it is needed during battles, or only on the field.
- Whether the choice is remembered as the launcher's setting is. It probably should be.

## What is already known

- `clim_music_set_folder(dir)` (`climatrol/music.c`) switches packs while running; NULL or "" turns packs off.
- It also sets `song = 0` and drops the queue, so as it stands **the new pack is silent for the current song**:
  the game's synth plays it until the next song request. To switch at once, keep the current song id and call
  `start_song` on the next `clim_music_before_mix`. Do not ask the game to queue the song again.
- It frees the track cache and bumps `folder_gen`; the loader thread may be mid-load. Check that switching
  quickly, several times, is safe.
- Packs: `clim_mods_list` (names) and `clim_mods_music_path` (folder) in `climatrol/mods.h`. The launcher stores
  `music_on` and `music_pack` in the window config; see `cycle_music` in `climatrol/menu.c`.
- `run.c` (`clim_boot_prepare`) applies the choice at start. In game, the config is saved by `save_cfg` in
  `platform_sdl.c`; check what `platform_switch.c` does.
- A screen drawn by the port should work like `climatrol/statscreen.c`: the game goes on behind it with the
  buttons blocked. Holding the game still silences it (the 68000 plays the music). The owner wants music and
  background to stay.
- A new field-menu row touches `ps2.options.asm`, `ext/macros.asm` (dispatch by row), `ext/partymenu.asm`
  (`PM_MenuArt`), `work/script.json` (label rows), `tools/build_edition.py` (the option list), then `crc32` in
  `game-rt.toml`. Rows now: Items, Techniques, Status, Equip, Macro, Map, Bestiary, Stats, Save.
- With no pack installed, say so or leave the choice out. Android and Switch use the same pack folders.

## Build and check

The host is immutable: build in the `grok-box` distrobox (`distrobox enter grok-box -- ...`). After any change to
the disassembly:

    python3 tools/build_edition.py
    CLIM_EDITION=rt python3 tools/validate_decoder.py
    CLIM_EDITION=rt python3 tools/resolve.py
    CLIM_EDITION=rt python3 tools/emit.py
    cmake --build build/cmake

AppImage: `bash packaging/build-appimage.sh`.

- Unit tests are `build/cmake/clim_*_test`. `clim_cycle_test` and `clim_save_test` take the stock ROM
  (`rom/climatrol.bin`) and a save; `clim_map_test` takes `rom/climatrol-rt.bin`.
- Headless: `climatrol_headless rom/climatrol.bin --sram FILE --music DIR --wav OUT --press BTN@FRAME+LEN
  --shot DIR --every K`. `--music` is fixed for the run, so mid-run switching needs the new in-game control to be
  driven by `--press`. `CLIM_MUSIC_LOG=1` prints each song requested.

## Pushing

The submodule `disasm/ps2-retranslation` is on a local `main` that tracks **ExcalZ's** repository. Never push
there. Push it first, to the owner's fork, then the main repo:

    git -C disasm/ps2-retranslation push fork HEAD:climatrol
    git push origin main

Never push to the main repo's `upstream` remote either.

## State at the start

- Pushed on 2026-12-25: main `c35fcb1`, submodule `fb87516`.
- The owner tested the AppImage: Save one press up from the top, music with the map open, no presses passing
  through to the game. The map and the music pack muting were tested earlier.
- No recorded test by the owner: hours played, the Stats screen, location in save details.
- The APK and Switch builds have not been rebuilt since these changes.
- The owner's saves and music packs under `~/.local/share/climatrol/` are theirs: only read, or work on a copy.

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.

## When done

Check with screenshots and a recorded WAV, rebuild the AppImage, and say how to test. Do not commit until the
owner has tested it.
