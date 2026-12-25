# Handoff, stage 13: a dungeon map

Written 2026-12-25. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

A map of the dungeon the party is in. The owner's words:

- It opens on the whole screen, zoomed out so the full map fits.
- A button zooms in, and the directions then move the map.
- Other buttons go to the other floors of the same dungeon.
- Stairs, chests and places of interest (story things, such as the body with the key and the letter in the first
  dungeon) are highlighted to be easy to see, and a legend says what each mark is.
- Stairs are labelled so the same staircase can be told on another floor.
- **A marker shows where the player is.**

Only this item. The rest of the list is in `TODO.md`, one stage each: hours played with the stats screen
(together), change music pack in game, Load beside Save in the menu, music pack converter.

## Decide with the owner first

How the map is opened (a field-menu row beside Save, a button, or both), and which buttons zoom and change floor.
It has to work with a gamepad, keyboard, touch (Android) and the Switch. Propose one layout and ask.

Also worth asking: whether chests and floors the party has not reached should show. The request does not say.

## What is already known

- `climatrol/widemap.c` reads the current map from RAM: chunk layout at `$9000` (plane B) and `$A800` (plane A),
  chunk table pointer at `$F714`, size in pixels at `$F720` / `$F722`, flags at `$F712`. In dungeons one plane is
  often a fixed picture (the pipes); the flags say which.
- Position: `level_index` `$C640`, `level_y_pos` `$C642`, `level_x_pos` `$C644`, all words.
- That is the **current** floor only. The game decompresses a floor when it is entered (`LoadLevelData` in
  `ps2.asm`, 20-byte entries at `LevelData`). Other floors have to be decompressed from the ROM by the port,
  without disturbing the running game. This is probably the largest part; settle it before drawing anything.
- Objects per level, chests included, are in the `LevelSpriteData` table (6 bytes each: kind, parameter, x, y;
  the format is described above `SpriteData_NoSprites`). Chest contents are `TreasureChestContentArray`; a
  chest's open flag is in `treasure_chest_flags` (`$C780`), indexed by the parameter. The body in Shure is
  `Obj_DeadBody`.
- **Not checked:** how stairs and exits are stored, how walls can be told from floor (collision data), and which
  other story objects there are. Find these in the disassembly before designing the marks.
- Floors and dungeon names: `places[]` in `climatrol/slotinfo.c` has one string per level id. Move it to a file
  of its own if the map uses it. The level runs per dungeon are also in `climatrol/backdrop.c`.
- Drawing over the game: `clim_slotinfo_draw` and `clim_desc_draw` are called from `climatrol/frame.c`;
  `clim_desc_box` and `clim_desc_text` give the game's window and font. `text()` needs ASCII through
  `clim_ascii_glyph`.
- The game must not advance while the map is open. The quit question already holds a running game; see how it
  does it.

## Build and check

Same commands and rules as `handoff-stage12.md`. For screenshots:

- Copy `~/.local/share/climatrol/climatrol.sram` (and `.sram.times`) to a scratch folder; it has saves in Nido
  (2nd and ground floor) and Paseo. Never run on the original: the headless build writes the save back.
- A second button press too early on the title screen is ignored while the game checks the files. With three
  used slots, `c` at frames 700 and 800 opens the slot window and a third at 900 loads file 1.
- In the field menu, Save is the sixth row.

## State at the start

- Committed locally, not pushed: the save window shows where each save was made (`1f7ae8e`).
- **Not committed:** the fix for the game's music playing under a music pack (`climatrol/music.c`, `music.h`,
  `TODO.md`). The owner will test it later. Do not commit it, or fold it into map work, until the owner says it
  is good. Builds in `dist/` include it.
- Seen in headless screenshots and not looked into: the game's small slot list shows broken names ("S i" for
  Zseth, "OM I" for Omar).
- The owner's music packs under `~/.local/share/climatrol/mods/` are theirs; leave them alone.

## When done

Check with screenshots, rebuild the AppImage, APK and Switch builds, and say how to test. Do not commit until the
owner has tested it.
