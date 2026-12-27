# Handoff, stage 22: widescreen polish

Written 2026-12-27. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

First of four items the owner asked for (`TODO.md`, "Asked for by the owner (2026-12-27)"). Only this one. The owner's
words:

> Polish: When transitioning into or out of houses/shops or towns, the wide "areas" show some "glitches" instead of
> black. Something tries to render there for a few milliseconds. The dim bars on the wide area are inconsistent.
> Perhaps we can get rid of them?

## Decide with the owner first

- "Get rid of them": the reading here is that the side areas keep showing the map at full brightness while a menu or
  window is open (no darkening). The other reading is black sides then. Ask.
- In what way the dimming looks inconsistent, and on which screen, if they can say.

## Where to look

Read from the code, not reproduced. Treat the causes as guesses until a captured frame shows them.

- `climatrol/wide.c`, `wide.h`: the sides come from the map only on screen `0x0C` (Level). Turning them off is
  immediate; turning them on waits `CLIM_WIDE_SETTLE` (8) frames. The dim has its own hold.
- `climatrol/widemap.c`: the side tiles are read from the map layout and chunk table in RAM. Guess: during a map load
  the screen still says Level while that RAM is half replaced, so the sides draw rubbish. The fade may matter too.
- `climatrol/vdp.c` (the `vdp_margin_entry` hook) and `climatrol/frame.c` (where the dim is applied).
- Sprite culling follows the same decision (`clim_cull_*`); check sprites in the sides too.

## How to check

- Reproduce first: run headless in widescreen from a **copy** of a save, walk through a door and a town edge both
  ways, and save every frame (`--shot DIR --every 1`, or what the headless build offers now). `CLIM_WIDE_LOG=1` logs
  the decision, though only every two seconds.
- After the fix, show before and after frames for each transition: house, shop, town, and a dungeon entrance.
- With the dim: field menu, shop, dialogue, and two windows in a row.
- `clim_wide_test` and `clim_widemap_test` pass; widescreen off gives the same picture as before.

## Build and check

The host is immutable: build the desktop port in the `grok-box` distrobox. Unit tests are `build/cmake/clim_*_test`.
`bash packaging/build-appimage.sh` for the AppImage; the APK and Switch builds are in `handoff-stage21.md`.

## After this (one stage each)

2. **Motavia clouds.** Transparent, overhead, in towns too, "similar to the effect with the pipes in the dungeons"
   (a fixed 512x256 plane, see `widemap.c`). Should cover the wide sides; settle with the owner whether it drifts,
   and keep it under windows. The art must be this port's own.
3. **Rolf's battle sprite from behind, with more colour detail.** A prototype only, shown beside the original in a
   picture. No game art, original or recoloured, may be committed.
4. **Docs:** features, testing and changed screenshots. Then v0.4.0.

## State at the start

- Pushed: `b73a41e`. Not committed: `TODO.md`, `handoff-stage21.md` and this file.
- The owner tested Android, Switch and the ROG Ally X (Steam Game Mode).
- The owner's saves and music under `~/.local/share/climatrol/` are theirs: only read, or work on a copy.

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs or music.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.

## When done

Say how to test, show the before and after frames, and what was not checked. Do not commit until the owner has tested.
