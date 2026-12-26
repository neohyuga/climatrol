# Handoff, stage 14: hours played and a stats screen

Written 2026-12-25. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

Two items from `TODO.md`, done together. The owner's words:

- "Show the hours and minutes played in each save's details and on a new stats screen."
- "A stats screen with: hours and minutes played; battles entered, won, retreated from and lost (game over);
  steps (a move of one tile in any direction counts as 1); MST gathered."

Only these. The counts can only start when they are built: existing saves start from zero. Say so.

## Decide with the owner first

- How the stats screen is opened: a field-menu row (it already has eight rows), a button, the
  launcher, or more than one.
- What "MST gathered" covers: battle rewards only, or also chests, items found and selling.
- Whether hours are real time (fast forward counts once) or game time, and whether the map, the quit question
  and a backgrounded app count.
- Whether steps on the Jet Scooter count.
- Counts belong to a save slot, as the Bestiary's do. Ask what a game over should keep: the loss happens after
  the last save, so loading it would forget the loss unless losses are stored apart from the slot's counts.

## What is already known

- The 8 KB save is full. Keep the counts beside it, as `climatrol/bestiary.c` does (`<save>.kills`): it already
  follows save, load, erase and new game through hooks in `PSII_Disasm/ext/bestiary.asm` (`BS_Save`, `BS_Load`,
  `BS_Erased`, `BSP_NEW`). Reuse those events rather than adding a second set.
- The game reports to the port through word registers (`$A15000`-`$A15015` bestiary, `$A15020` map; `bus.c`).
- The save details window is `climatrol/slotinfo.c`. It already shows the date, place and party; check the new
  line fits.
- `money_owned` is `$FFFFC620`. A game over goes to `GameOverScreen` in `ps2.asm`. Retreat is `BM_Retreat`
  (`ext/macros.asm`) into the stock run routine, which can fail: count the escape, not the attempt. Escapes by
  technique are a second path.
- **Not checked:** where a battle starts and where it is won, where rewards are added, and where a step ends.
  `ext/searchencounter.asm` and `ext/improvement.asm` both deal with step boundaries; start there.
- Scripted fights and the story's forced losses may not be ordinary battles. Find them before counting.
- A new field-menu row follows stage 13's `field_map`: `ps2.options.asm`, `ext/macros.asm` (dispatch by row),
  `ext/partymenu.asm` (`PM_MenuArt`), `work/script.json` (label rows), `tools/build_edition.py` (the option
  list), then the new `crc32` in `game-rt.toml`.

## Build and check

As in `handoff-stage12.md`, and after any change to the disassembly run, in the same distrobox:

    python3 tools/build_edition.py
    CLIM_EDITION=rt python3 tools/validate_decoder.py
    CLIM_EDITION=rt python3 tools/resolve.py
    CLIM_EDITION=rt python3 tools/emit.py

For screenshots see stage 13's notes. The headless build now also takes `--map map|next|prev@FRAME`. No virtual
X display was available on 2026-12-25, so key, pad and touch handling could not be driven.

## Pushing

The submodule `disasm/ps2-retranslation` is on a local `main` that tracks **ExcalZ's** repository. Never push
there. Push it first, to the owner's fork, then the main repo:

    git -C disasm/ps2-retranslation push fork HEAD:climatrol
    git push origin main

Never push to the main repo's `upstream` remote either.

## State at the start

- Pushed on 2026-12-25: main `667de36` (dungeon map), submodule `a5e8545` (Map menu row).
- The owner tested the map (floors, zoom, chests opened and unopened) and the music pack fix.
- Location in save details has no recorded test by the owner.
- Seen and not looked into: the game's small slot list shows broken names ("S i" for Zseth, "OM I" for Omar).
- The owner's saves and music packs under `~/.local/share/climatrol/` are theirs: only read, or work on a copy.

## Rules

- No ROM, patched ROM, save, extracted game data or generated C in any commit. Do not download ROMs.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.

## When done

Check with screenshots, rebuild the AppImage, APK and Switch builds, and say how to test. Do not commit until the
owner has tested it.
