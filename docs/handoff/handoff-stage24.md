# Handoff, stage 24: the MST window, then the other characters' battle sprites

Written 2026-12-27. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## Tasks, in this order

Items 4 and 5 of `TODO.md`, "Asked for by the owner (2026-12-27)".

1. **The MST window.** In the field menu its right border is cut off by the screen's edge. The owner suggests moving
   it slightly left so the whole frame shows.
2. **Battle sprites of the other playable characters**, seen from behind, with the detail Rolf now has. The owner
   tried Rolf's with the sword and FOI and called it a clear improvement.

Show the owner pictures of each before asking to commit.

## 1. The MST window

Seen headless (field menu, 320 wide): the window starts at the party panel's column and runs past column 39.

- `disasm/ps2-retranslation/PSII_Disasm/ext/partymenu.asm`: `PM_MesetaLayout` places it at `PM_PANEL_COL` (28) when
  `field_load` is on. The panel is `PM_PANEL_W` (10) cells inside its borders.
- `WinArt_Meseta` (`ps2.asm`) is `border 11`, so it looks one column wider than the panel: column 27 should fit it.
  This is read from the source and one picture, not tried.
- It is an assembly change: rebuild with the four steps in `docs/BUILDING.md`. Check that opening and closing the
  menu, and each of its entries, leaves nothing of the window behind, one column further left too.

## 2. The other characters

State: Rolf's prototype is committed (`climatrol/battler.c`, `battler.h`, hooks in
`frame.c`, `vdp.c`, `vdp.h`, `CMakeLists.txt`). It is off unless `CLIM_ROLF_PROTOTYPE=1`. The owner approved how it
looks, so make the finished feature on without the variable.

How it works: pixels of the character's tiles are sorted by palette index into materials (hair, armour, suit, skin),
each run of a material is shaded as a rounded form, and the difference is added after the lines are composed.

For each of the other seven (`Battle_CharObjectPtrs` order: Rolf, Nei, Rudo, Amy, Hugh, Anna, Kain, Shir; the
retranslation shows some names differently, such as Rudger and Anne):

- A material table of their own. Palette indices that are armour on Rolf may be something else on them. Nei, Hugh
  and Shir draw with palette line 1, not 0 (the `$20000000` in the pointer table).
- Art size in tiles: `WT_PartyArtTiles` in `ext/wintext.asm` (109, 95, 124, 93, 102, 103, 102, 93).
- Battle object: `$FFFFE400 + character id * $80`, first art tile at `+8` (read from `ps2.asm`; verified for Rolf
  only).
- Amy and Shir share art, as do Hugh and Kain.
- Rolf's hair strands are placed from the object's x. Other heads need their own treatment, or none.
- Attacks move and change the sprite. Look at every pose: attack, technique, item, gun, slasher, being hit.
- Left-handed attacks have their own mappings (`ext/lhmaps.asm`).

Not yet checked for Rolf either: a hit flash, item use, gun poses, widescreen.

## Getting pictures

- The owner's save (`~/.local/share/climatrol/climatrol.sram`, work on a copy) holds Rolf (named Zseth), Nei, Rudger
  and Anne. The other four need the party set by poking `party_member_id` and `party_members_num`, or another way.
- For gun poses, give a character a gun in the copy of the save, or poke it in RAM; the owner could not equip one.
- Headless: `--press start@700+4 --press start@900+4 --press c@F+4` with F = 1100, 1250, 1400, 2050, 2150, 2250,
  2350, 2450 continues the save into the town. `--battle 2700:1` with `--poke 2690:c640:0 --poke 2690:c641:0` starts
  Biting Ants on the Motavia backdrop. `--press c@F+4` with F = 3000, 3040, 3080, 3120, 3160, 3200 plays a round.
- Comparison pictures go in `../screenshots/stage24/`, outside the repo: no game art in commits.

## Check

- Unit tests are `build/cmake/clim_*_test`; `cycle`, `map` and `save` need copies of a ROM (and a save for two).
- With the shading, frames differ only inside the characters' own pixels; outside battle they are identical.

## Build

The host is immutable: build the desktop port in the `grok-box` distrobox. `bash packaging/build-appimage.sh` (in the
distrobox), `bash packaging/build-switch.sh` (host, podman), `bash packaging/build-apk.sh` (in the distrobox).

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs or music.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.

## After this

6. **Docs:** features (widescreen, clouds, the battle sprites), testing and changed screenshots. Then v0.4.0
   (`handoff-stage21.md`).
