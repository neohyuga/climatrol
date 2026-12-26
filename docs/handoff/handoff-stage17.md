# Handoff, stage 17: what the chests contain, in the map view

Written 2026-12-26. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

The owner's words: "adding what the chests contain in the map view."

Only this. The music pack converter is the item after it (see `TODO.md`).

## Decide with the owner first

- Where the contents show: written beside each chest (crowded at full view), only when zoomed in, a list beside the
  map with the chests numbered, or something else. Show mock screenshots if it helps.
- Whether unopened chests tell their contents, or only opened ones. This is a spoiler choice; also ask whether they
  want a way to turn it off.
- What an opened chest shows: what was in it, or just "Opened" as now.

## What is already known

- The map is the port's own: `climatrol/map.c` (drawing, legend) and `climatrol/mapdata.c` (reads the player's ROM).
  `ClimMark` has no contents yet. `objects()` in `mapdata.c` finds the chests; `param` is the chest's number.
- The game's handler is `ObjType_TreasureChests` in `PSII_Disasm/ps2.asm`. `TreasureChestContentArray` is a table of
  words, chest number 1 first: bit 15 set means an item (low byte = item id), otherwise meseta, and 0 is garbage.
- Its values differ with `improvement_rebalance`, so read the table from the running ROM. Get its address from the
  listing as `tools/gen_map.py` does for the other tables. Do not copy the contents or item names into the source.
- A chest flag with bit 7 set means locked (`TreasureChest_Locked`).
- The port already reads item records for descriptions (`tools/gen_desc.py`, `climatrol/desc.c`). **Not checked:**
  where the item names are with `long_item_names`, and how the map's own lettering handles their length.
- **Not checked:** chests whose sprite record has 0 in the low two bits (some in `SpriteData_SkureB2`), and the ones
  `LoadSpritesInLevel` adds itself (levels `$11` and `$63`). Confirm which handler and number each uses.
- **Possible bug in the current map, unverified:** for level `$63` the game gives the added chest `$2E = $0035`, which
  reads as an event flag (`$C735`), while `mapdata.c` marks it opened from `$C780+$35`. Check it while there.
- A chest mark on the map must show the same contents the game gives. Check every chest of every dungeon in
  `clim_map_test`: each number is inside the table and each item id has a name.

## Build and check

The host is immutable: build in the `grok-box` distrobox (`distrobox enter grok-box -- ...`). The task should need no
change to the disassembly. If it does, or if `tools/build_edition.py` changes, run these one at a time.
`validate_decoder.py` exits 1 on two length failures that were there before, so chaining with `&&` silently skips the
rest:

    python3 tools/build_edition.py
    CLIM_EDITION=rt python3 tools/validate_decoder.py
    CLIM_EDITION=rt python3 tools/resolve.py
    CLIM_EDITION=rt python3 tools/emit.py
    cmake --build build/cmake

- `resolve.py` stops with "the code has moved" when the ROM shifts: update the `PM_Stock` `rts` address in
  `analysis-rt/manual_targets.toml` from `build/disasm-rt/ps2.lst`, then `crc32` in `game-rt.toml`.
- A change to the disassembly must sit under a port option, or the base CRC check fails.
- AppImage: `bash packaging/build-appimage.sh`.
- Unit tests are `build/cmake/clim_*_test`. `clim_cycle_test` and `clim_save_test` take the stock ROM
  (`rom/climatrol.bin`) and a save; `clim_map_test` takes `rom/climatrol-rt.bin`.
- Headless: `climatrol_headless rom/climatrol.bin --sram FILE --press BTN@FRAME+LEN --shot DIR --every K`. It writes to
  the save file, so always give it a copy (and copy `.stats`, `.times`, `.kills` with it). It takes at most 64
  `--press` options; `--poke FRAME:ADDR:BYTE` and `--ram FRAME:FILE` set and dump memory.

## Pushing

The submodule `disasm/ps2-retranslation` is on a local `main` that tracks **ExcalZ's** repository. Never push there.
Push it first, to the owner's fork, then the main repo:

    git -C disasm/ps2-retranslation push fork HEAD:climatrol
    git push origin main

Never push to the main repo's `upstream` remote either.

## State at the start

- Pushed on 2026-12-26: Load in the field menu. The owner tested it (device not recorded).
- No recorded test by the owner: saving the music choice, hours played, the Stats screen, location in save details.
- The APK and Switch builds are older than the music and Load changes.
- `docs/images/03-field-menu.png` shows neither the Music nor the Load row.
- The owner's saves and music packs under `~/.local/share/climatrol/` are theirs: only read, or work on a copy.

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.

## When done

Check with screenshots (several dungeons, full view and zoomed, opened and unopened chests), rebuild the AppImage, and
say how to test. Do not commit until the owner has tested it.
