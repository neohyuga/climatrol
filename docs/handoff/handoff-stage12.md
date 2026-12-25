# Handoff, stage 12: say where each save was made

Written 2026-12-25. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

On the save slot window, show where the slot was saved: the town's or dungeon's name and, where it applies, the
floor. Example: `Paseo`, `Nido, 2nd floor`, `Motavia`.

Only this item. The rest of the owner's list is in `TODO.md`, to be taken in this order, one stage each:
location in saves (this), dungeon map, hours played with the stats screen (together), change music pack in game,
Load beside Save in the menu, music pack converter. The hours and the stats can only count from when they are
built; say so to the owner if that matters to the order.

## What is already known

- The window is drawn by `climatrol/slotinfo.c` over the game's slot window: a box of 26 x 8 cells at cell
  (2, 12) with the file number and date, then the party two to a row. A location line probably needs a ninth or
  tenth row; check it does not cover the slot window or its message.
- A slot is 1024 bytes of `bus_sram`. The party block at +768 is a copy of RAM from `$C600`, so the level
  (`level_index`, `$C640`, a word) is at +0x340 of the slot and the planet (`$C658`) at +0x358. Existing saves
  already hold it, so old slots can show their location too. Read from real saves: `$04` Paseo, `$1B` and `$1D`
  Nido's floors.
- The level ids are `LevelID_*` in `disasm/ps2-retranslation/PSII_Disasm/ps2.constants.asm` (`$00` to about
  `$5D`). `climatrol/backdrop.c` has them grouped by place. The labels give the floors (`ShureGroundF`,
  `CreviceB2`).
- Not checked: whether the game or the port already has the places' names as the retranslation spells them.
  Look before typing a table, and take the spelling from the game's own text. `desc.h` draws text in the game's
  script (`clim_desc_text`, ASCII through `clim_ascii_glyph`).
- Saves can be made in dungeons and on the field in this port, not only in towns.

## Build and check

The host has no cmake: build inside distrobox. Do not install packages on the host.

    distrobox enter grok-box -- bash -c "cd $PWD && python3 tools/build_edition.py && cmake -S . -B build && make -C build -j16"
    for t in build/clim_*_test; do ...; done    # save_test and cycle_test take rom/climatrol.bin and a COPY of a save
    distrobox enter grok-box -- bash -c "cd $PWD && bash packaging/build-appimage.sh"
    distrobox enter grok-box -- bash -c "cd $PWD && bash packaging/build-apk.sh $PWD/third_party/SDL3-3.4.22"
    bash packaging/build-switch.sh              # from the host (podman)

To see a screen without a window, use `build/climatrol_headless` with a copy of `../saves/switch/psii.sram`:

    P="--press start@400+5 --press start@520+5"
    for f in 700 800 900 1000 1100 1800 1900 2000; do P="$P --press c@$f+5"; done   # Continue, into Paseo
    build/climatrol_headless rom/climatrol.bin --sram COPY --wide 16:9 --frames 2901 --shot OUTDIR $P

It also takes `--poke FRAME:ADDR:BYTE`, `--battle FRAME:FORMATION`, `--music DIR` and `--wav FILE`. The owner's
desktop save is in `~/.local/share/climatrol/`; only ever read it or work on a copy.

## Rules

- No ROM, patched ROM, save, extracted game data or generated C in any commit. Do not download ROMs.
- Commit only when the owner asks. Ask before anything public (push, PR, issue, release). Stage 12 starts with
  `main` ahead of `origin/main`, unpushed.
- Do not change the disassembly to force a match.
- Commit author stays the GitHub no-reply address already configured.

## State at the start

Committed on 2026-12-25: battle backgrounds, the richer save window, the question before quitting, and the
sound effects fix for music packs (the owner confirmed the effects by ear). Builds in `dist/` are current. The
owner has music packs under `~/.local/share/climatrol/mods/music/` and originals in `music-originals/`; leave
them alone.
