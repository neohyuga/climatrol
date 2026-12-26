# Handoff, stage 16: Load in the field menu

Written 2026-12-26. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

One item from `TODO.md`. The owner's words:

- "A Load entry in the in-game menu beside Save, so a save can be loaded from anywhere."

Only this. The music pack converter is the item after it.

## Decide with the owner first

- Where the entry goes. The field menu has ten rows now (Items, Techniques, Status, Equip, Macro, Map, Bestiary,
  Stats, Music, Save) and the owner wants Save last. Check whether an eleventh row fits above the MST window before
  offering it; the other way is one row that asks Save or Load.
- Whether to ask "are you sure" first, since everything since the last save is lost.
- Where the party appears after loading: where it was saved, as Continue does it, or somewhere else.
- Whether Load is needed anywhere besides the field (during battles, in shops).

## What is already known

- Continue (in `ps2.asm`, about `loc_D3B6`) is the stock load: `WinID_SaveSlots`, the slot's first name letter at
  `$200739` tells whether it is used (script `$130A` if not), `LoadSavedData` with `d0` = the slot, then the Data
  Memory building (`building_index`, `portrait_index`, `$FFFFF764`, `$FFFFF766`, `game_screen`).
- The Data Memory room leaves for `level_index` / `level_y_pos` / `level_x_pos`. `ext/fieldsave.asm` writes the
  party's position into those fields when saving, which is why Continue puts the party back where it stood.
- `ext/fieldsave.asm` is the model for a row that opens the slot window: its routines, B back to the menu.
- **Not checked:** what a load from the map leaves behind that the title screen would have cleared (objects,
  event state, windows, the Jet Scooter, the running song, `FS_FILE_NAME` and the leader's level). Compare with
  what happens between the title screen and Continue.
- The port's own files follow save and load through hooks: `LoadSavedData` calls `BS_Load`
  (`ext/bestiary.asm`) for the Bestiary. Check that the play time and stats counts (`climatrol/stats.c`) reload
  with the slot too, and that the time since the last save does not stay in them.
- A new field-menu row touches `ps2.options.asm`, `ext/macros.asm` (dispatch by row; Save is
  `5+field_map+bestiary+field_stats+field_music`), `ext/partymenu.asm` (`PM_MenuArt` and the menu's height),
  `work/script.json` (label rows), `tools/build_edition.py` (the option list), then `crc32` in `game-rt.toml`.
  `ext/fieldmusic.asm` is the latest example.

## Build and check

The host is immutable: build in the `grok-box` distrobox (`distrobox enter grok-box -- ...`). After any change to
the disassembly run these one at a time. `validate_decoder.py` exits 1 on two length failures that were there
before, so chaining with `&&` silently skips the rest:

    python3 tools/build_edition.py
    CLIM_EDITION=rt python3 tools/validate_decoder.py
    CLIM_EDITION=rt python3 tools/resolve.py
    CLIM_EDITION=rt python3 tools/emit.py
    cmake --build build/cmake

AppImage: `bash packaging/build-appimage.sh`.

- Unit tests are `build/cmake/clim_*_test`. `clim_cycle_test` and `clim_save_test` take the stock ROM
  (`rom/climatrol.bin`) and a save; `clim_map_test` takes `rom/climatrol-rt.bin`.
- Headless: `climatrol_headless rom/climatrol.bin --sram FILE --press BTN@FRAME+LEN --shot DIR --every K`. It
  writes to the save file, so always give it a copy.

## Pushing

The submodule `disasm/ps2-retranslation` is on a local `main` that tracks **ExcalZ's** repository. Never push
there. Push it first, to the owner's fork, then the main repo:

    git -C disasm/ps2-retranslation push fork HEAD:climatrol
    git push origin main

Never push to the main repo's `upstream` remote either.

## State at the start

- Pushed on 2026-12-26: the in-game music pack change (field menu row Music). The owner tested it (device not
  recorded) and accepts that the place in the song is approximate.
- No recorded test by the owner: saving the music choice, hours played, the Stats screen, location in save details.
- The APK and Switch builds are older than this change.
- `docs/images/03-field-menu.png` does not show the Music row.
- The owner's saves and music packs under `~/.local/share/climatrol/` are theirs: only read, or work on a copy.

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.

## When done

Check with screenshots (load from a town, the overworld and a dungeon, then walk and save again), rebuild the
AppImage, and say how to test. Do not commit until the owner has tested it.
