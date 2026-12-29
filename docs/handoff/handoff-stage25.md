# Handoff, stage 25: music after a battle on the Jet Scooter, and a battle background for the water

Written 2026-12-29. Work in `~/Development/active-projects/climatrol/src` (the git repo). Released: v0.4.1.

## Tasks, in this order

Both are under "Asked for by the owner (2026-12-29)" in `TODO.md`.

1. **Bug: the wrong song keeps playing on the Jet Scooter.** Riding on the water on the Motavia field:
   - after a battle, the "battle won" song carries on once the game is back on the field;
   - after loading a save made on the Jet Scooter (the load itself works), the song of the loading screen (the list
     of experience needed for each next level) carries on once the game is on the field.
2. **Feature: a different battle background for battles on the Jet Scooter.**

The owner found the bug on the current builds; the device was not said.

## 1. The music

A lead from reading the source. **Not reproduced or tested**; check it before building on it.

In `disasm/ps2-retranslation/PSII_Disasm/ps2.asm`:

- A level's load queues the level's music through `UpdateSoundQueue`, which writes the one byte `sound_queue` and
  records the song at `$FFFFF640`.
- `Obj_JetScooter`'s first run, with `jet_scooter_flag` (`$FFFFC652`) set, writes `$D8` to the same byte (at
  `loc_4946`; presumably the scooter's own sound).
- If both happen before the sound driver reads the byte, `$D8` replaces the field music: the old song goes on, and
  the game believes the field music is playing.

To do:

- Reproduce it first: headless, from a copy of a save, with a temporary print of the `sound_queue` writes. See
  what each write is and in which frame.
- Find out whether the stock game does the same (the retranslation's `improvement_fixes` and the untouched ROM).
  Tell the owner either way.
- Check with a music pack on and off (`climatrol/music.c` follows what the game queues).
- The fix may belong in the submodule (queue the scooter's sound a frame later, or the music again after it). That
  means a new `crc32` in `game-rt.toml` and the four build steps of `docs/BUILDING.md`. Push the submodule with
  `git -C disasm/ps2-retranslation push fork HEAD:climatrol`, never to its `main`.
- Then check: after a win, after running away, after loading on the scooter, getting on and getting off.

## 2. The battle background

- `climatrol/backdrop.c` picks the picture by map (`places`), so a battle on the water gets the Motavia one. It
  also needs `jet_scooter_flag` on the world map (`level_index` 0). Check the flag still holds during the battle.
- The pictures are made by `tools/make_backdrops.py`; add one to it and to the enum in `backdrop.h`, in the same
  order. `tools/build_edition.py` runs it.
- Proposed, not asked for: open water with a far shore under Motavia's sky. Show the owner pictures at 4:3, 16:9
  and 21:9 before committing.
- Check that battles on foot still get the old Motavia picture.

## Getting there

- The owner's save is at `~/.local/share/climatrol/climatrol.sram` (read only, work on a copy). They have the Jet
  Scooter now; where the save stands was not checked.
- Otherwise poke the flags: `$FFFFC716` non-zero makes the scooter available. `--battle` starts a battle.

## Check

- Unit tests are `build/cmake/clim_*_test`; `cycle`, `map` and `save` need copies of a ROM (and a save for two).
- Build the desktop port in the `grok-box` distrobox. `bash packaging/build-appimage.sh` (distrobox),
  `bash packaging/build-switch.sh` (host, podman), `bash packaging/build-apk.sh third_party/SDL3-3.4.22`
  (distrobox).

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs or music.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.
