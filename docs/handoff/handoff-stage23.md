# Handoff, stage 23: Rolf's battle sprite, a prototype

Written 2026-12-27. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

Third of four items the owner asked for (`TODO.md`, "Asked for by the owner (2026-12-27)"). Only this one: more colour
detail in the players' battle sprites, seen from behind. The owner expects that new pixels may look off, so **a
prototype for Rolf only**, to look at before anything more is done. The save the owner plays may call Rolf by another
name (the game lets the player name him).

Show it beside the original in one picture, both enlarged by a whole number and on a battle background, standing and
through the attack frames if there is more than one. Then stop and ask whether it is worth carrying on.

## Where to look

Read from the code or not at all; verify before relying on it.

- `climatrol/vdp.h`, `vdp.c`: `vdp_sprite_art` (a picture per sprite-table entry) and `vdp_tile_art` (per tile) replace
  what a sprite shows without changing what the game reads. Climatrol does not load any such pictures yet.
- A sprite has one 16-colour palette line, shared with other things on the screen. Find which colours Rolf's line has
  free in battle before deciding how "more colour detail" can be done. Drawing from colours of the port's own (as
  `backdrop.c` does, after the line is composed) is the other way. Say which was chosen and why.
- The palette fades and flashes (a battle opening, a hit): the new colours must follow, as `clim_clouds_lit` and the
  backdrop's shading do.
- `tools/sprites/` and `tools/spritemod_proof.py` may help; they were not checked for this task.
- `--battle FRAME[:FORMATION]` on the headless build starts a battle. `tools/battle_probe.py` was written for Phantasy
  Star IV; expect to drive the headless build yourself.

## Art and what may be committed

No game art, original or recoloured, may be committed, and that includes screenshots of it used as source data. A
prototype that reads the game's pixels at run time and adds the port's own shading is fine; a stored picture of Rolf is
not. Keep the comparison pictures outside the repo (`../screenshots/stage23-sprite/`).

## Check

- Unit tests are `build/cmake/clim_*_test`; `cycle`, `map` and `save` need copies of a ROM (and a save for two).
- With the change off, or outside battle, frames are identical to before.

## Build

The host is immutable: build the desktop port in the `grok-box` distrobox. `rom/climatrol.bin` is what
`build/cmake/climatrol_headless` takes. `bash packaging/build-appimage.sh` (in the distrobox),
`bash packaging/build-switch.sh` (host, podman), `bash packaging/build-apk.sh` (in the distrobox).

Headless runs that save every frame fill the scratch space quickly: keep only the frames needed.

## State at the start

- Stages 22 (widescreen) and the clouds are pushed; the owner tested both on the ROG Ally X.
- Android and Switch are built with them and not yet tested by the owner.
- The owner's saves and music under `~/.local/share/climatrol/` are theirs: only read, or work on a copy.

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs or music.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.

## When done

Show the comparison picture, say how it was made and what was not checked, and do not commit until the owner has seen it.

## After this

4. **Docs:** features (widescreen, clouds), testing and changed screenshots. Then v0.4.0 (`handoff-stage21.md`).
