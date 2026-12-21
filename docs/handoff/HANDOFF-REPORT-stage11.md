# PSII recomp, stage 11 (Modern menus, dimmed widescreen bars)

No commits. Nothing was pushed. `HEAD` is still `0557be5` (`Modern menus: the save slots are drawn by the port, with dates.`). The branch is 24 commits ahead of `origin/main`, the same count as the start of this stage. Scope taken from `handoff-stage11.md`. Nothing in `runtime/` was edited or deleted. `runtime/` is not linked. `tools/build_android.sh` was not edited. The stage 9 APK and AppImage in `src/dist/` were not rebuilt. This report sits next to the other reports, outside the git repo. The working tree in `src/` is dirty with the thirteen files below. No ROM, patched ROM, or music file was added to the tree.

## 1. What changed

Modern menus now cover the field menu, the battle command menus, and the shops, still as a read of RAM drawn over the picture. The game keeps its own windows and its own cursor. A field menu in widescreen keeps the map in the bars and darkens those columns. A doubled sound effect at 4x is left as the game wrote it.

| File | Change |
|---|---|
| `psii/modern.h`, `psii/modern.c`, `psii/modern_test.c` | One list for field, battle, and shop. The picker, the erase/load/save title, the card boxes, and the tap queue are inline so the test stays header-only. |
| `psii/modern_draw.c` | Draws that list. Save cards grew tall enough for a portrait, and the title is Load, Save, or Erase. |
| `psii/slots.h`, `psii/slots.c` | `psii_glyph_char` for the charset index. Each card records the lead character id. |
| `psii/platform_headless.c` | A Modern shot is taken when `psii_modern_shown()` is above 0, so a field or shop list is shot the same way the slots are. |
| `psii/platform_sdl.c` | The same gate. A finger or a real mouse button on a save card queues pad edges, then C. |
| `psii/wide.h`, `psii/wide.c`, `psii/wide_test.c` | A window no longer turns the bars off. It dims them, and the dim is held across the gap between two windows. The left-of-camera screen x is a function the test can call. |
| `psii/frame.c` | After the widescreen compose, margin columns are `RGB * 2 / 5`. The centre 320 is left alone. |
| `psii/sound.c` | A comment. At 4x the single sound queue can drop a second effect. No second queue was added. |

### Menus

`psii_modern_update` still runs only when Display > Menus is Modern, and only on a frame that is shown. It walks `Window_draw_cache` (`$FFFFDF00`, 16 bytes a window, the id at +14). `Windows_opened_num` is `$FFFFDE04`, masked to 15. The top id is the last opened window.

A script or a yes/no on top hides the overlay: `$08`, `$09`, `$1C`, `$1F`, `$20`, `$21`, and the battle message `$65`. Otherwise the topmost choice wins. A sheet (stats, a meseta line) is used only when nothing else is open. Persistent battle HP windows `$5C`–`$5F` are neither, so they do not open an overlay. Name entry (`$24`) and the Library (`$26`) stay the game's own windows, as do house, profile, regroup, and tower windows.

Choices that open the field list: `$01` `$02` `$03` `$04` `$05` `$06` `$0A` `$10` `$11` `$12` `$13` `$19` `$1A` `$1B` `$1D` `$1E` `$39` `$3A`. Battle: `$60` `$61` `$63` `$64` `$66` `$67` `$68` `$69`. Shop: `$22` `$27` `$28` `$5B`. Sheets: field `$07`, `$0F`, `$0B`–`$0E`, `$14`–`$18`, `$5A`; shop meseta `$23` is skipped while the inventory `$28` is under it.

The list is filled from RAM, with ROM addresses taken from `ps2disasm` (`InventoryData` `$12D68`, `TechniqueData` `$13568`, `StoreEquipItemArray` `$1160E`, `EnemyNames` `$1779E`). Names are the four charset-index bytes at `$FFFFC660`. Item and technique strings stop on the byte `$C4` and keep `$00` as a space. A price doubles only when the planet word `$FFFFC658` is not Motavia and Rolf's head byte at `$C020` is the Magic Cap `0x29`. Equipped items draw a green `E`. The cursor is the byte at `$FFFFDE50`. A strength sheet has no cursor of its own (`selected` is −1). One `shown` ramp of 0.25 is shared; the kind lags until the fade hits 0, so the last list keeps drawing while it fades.

The slot title comes from the screen and the title's game-select word `$FFFFDED0`. Screen `$0C` or `$10` is Save. On the title, word 2 is Erase and anything else is Load. The four cards are the same set in every case. Each card is 292 by 44. The lead party id (SRAM offset 776, or −1 when the slot is empty) picks a portrait: compressed art, the 32-byte CRAM palette at `$12404 + id*32`, and the 10×12 plane map at `$150C4`. This port's tiles are packed 4bpp (even x is the high nibble). Colour 0 is transparent. The face is 36 pixels on the card's scale.

A tap does not write `$DE50`. It queues one-frame DOWN or UP edges, with a release between them, then one frame of C. The shorter wrap on four slots wins, and a tie of two steps uses down. The same card is just C. `psii_modern_slot_pad` returns that byte once a frame and only while the slots are the active window. The SDL finger path and a real mouse button (not the touch-synthesized mouse id) use the same hit boxes the drawer uses.

### Widescreen

`psii_wide_planes_for` no longer returns 0 because a window is queued or open. Bars still stay off when widescreen is off, the VDP is not 320, the screen is not field `$0C`, or the game is paused, in a script (`$FFFFCD10`), or in a demo. A building (`$10`) stays a centred 320: map RAM past the room still holds the last town.

`psii_wide_dim_for` is 1 only when the bars would be on and a window is open or queued. `wide.c` holds that dim for `PSII_WIDE_SETTLE` (8) frames after the reason clears, and refreshes the hold every frame the reason is true, so the gap between two of the game's windows does not flash the bars at full brightness. Pause or a building clears the bars immediately, and the dim goes with them. `frame.c` darkens only `x < xoff` and `x >= xoff + 320`, by `* 2 / 5`, after the compose. At full overlay alpha a Modern menu covers the bars. The dim shows through while the menu is fading, and for Original menus.

`psii_cull_screen_x` is the old hook's screen x: distance from the camera, folded by the map width when the map wraps, then `+ 0x80`, clamped at 0. An object 48 pixels left of the camera is screen x 80. On a 16:9 frame the cull floor is `0x80 - 40 - 32` (56), so 80 is kept. A fan translation whose bytes at those hooks do not match still falls back to the game's own culling. That is noted in `wide.h` and was not changed.

### Fast forward

No setting was added, and hold-Tab was not added. Tab, the pad's right shoulder, and the `>>` button still cycle 1x, 2x, and 4x, and the choice is still not saved. Hidden frames still skip the sound driver, so music stays at 1x. The game's queue is one slot. A second effect written before the next driver run replaces the first, and at 4x that run is one frame in four. The comment in `psii_sound_tick` says so. No second queue was built.

## 2. Findings

### What a headless Modern run actually showed

Copies of the owner's save, never the file itself. Start, down, C reaches the slot screen by frame 2000. The overlay reads `Load game`. The four cards are ROLF, ROLF, ROLF, and ROLF, slot 1 in gold, each with Rolf's face. This save's date field reads `no date` on every card. Two extra downs and C change the title to `Erase game` and leave the same four cards.

C on slot 1 loads into a script (`we meet again, ROLF`). The overlay stays off for that script and for the later line `be careful out there!`. By frame 4400, after the dialogue, C opens the field menu in Paseo (screen `$0C`). The overlay is titled `Menu`, with Item selected, then State, Tech, Strength, Equip. The next C is `Items`, with ROLF selected and NEI. The next C is Rolf's list: hint `HP 19/19  TP 15/15`, then KNIFE, CARBONSUIT, and SHOES, each with a green `E`, KNIFE selected. A further mash in an earlier run reached the game's own item window and then `ROLF uses KNIFE` / `Nothing happens.` Those frames are the game's picture, 320 wide, so the overlay yielded.

No headless run reached a battle or a shop. The battle and shop fillers are in `modern.c` and the picker tests name those window ids. The pictures were not looked at. Strength, techniques, equip, state, and order are filled the same way and were not given their own shot.

### Picture identity

The binary from before this stage, `src/build/cmake/psii_headless` at 16:12 (1598952 bytes), was copied to `/tmp/psii_headless_stage10` before the first rebuild.

Original menus, 300 frames, no save file: the last frame matches that binary with widescreen off (320×224) and at 16:9 (400×224). A field with no window, 16:9, frame 4499, also matches. A field menu, 16:9, frame 4799, does not: the old bars are black and the new bars are the map at `* 2 / 5`. Samples at x=8: `(72,72,72)` becomes `(28,28,28)`, `(145,145,145)` becomes `(58,58,58)`, `(255,72,145)` becomes `(102,28,58)`. The centre column is the same on both pictures: `(0,145,0)`, `(109,72,0)`, `(72,72,72)`, `(0,72,109)`. Title and slot screens are screen `$04`, so they never take bars.

### Left of the camera

No headless scene put an object left of the camera, so no sprite was seen in the left bar. The unit test is the constructed case: screen x 80 for an object 48 pixels left, which is above the 16:9 floor of 56, and the same 80 after a wrap (`object 2100`, camera `100`, width `2048`). The first expected value (`2000, 100, 2048` wrapping to `0x80-148`) was wrong: that distance folds to −148, plus `0x80` is −20, and the function returns 0. The test now uses the pair that lands on 80.

## 3. What was tested

```
cmake --build src/build/cmake --target psii_menu_test psii_wincfg_test psii_patch_test psii_slots_test psii_modern_test psii_wide_test psii_headless psii_headless_modern --parallel
cmake --build src/build/cmake --target psii psii_wide_test --parallel
```

Both builds exited 0 under `-Wall -Werror`. The first `psii_wide_test` failed on the bad wrap expectation above. After that one-line test change, the six programs printed:

```
menu ok
window config ok
patch ok
slots ok
modern ok
wide choice ok
```

`psii_modern_test` does not link `modern.c`. It checks the picker (shop inventory under meseta, a script on top, a battle command over the HP windows, a strength sheet, name entry left alone), the field page, save versus erase versus load, the four card boxes and a hit on the third, and the tap queue (up is shorter from slot 0 to slot 3, down wins a two-step tie, the current card is just C). `psii_wide_test` expects bars on when a window is queued or open, dim in those two cases, no dim when the field is clear, paused, or a building, and the cull numbers above. `psii_slots_test` still uses `PsiiSlotView`, so the new `lead` field on `PsiiSlotCard` does not change it. The SDL `psii` target linked, including `platform_sdl.c`. It was not launched.

Headless, Rev A `src/rom/psii.bin`. Every run below exited 0 and printed `stopped after N frames` with no `FATAL` line. The owner's `save.sram` was never passed. Each `--sram` is a copy made with `cp -a`.

Boot identity, no `--sram`, last frame only:

```
psii_headless rom/psii.bin --frames 300 --shot DIR --menus original --wide off
psii_headless rom/psii.bin --frames 300 --shot DIR --menus original --wide 16:9
```

Old binary and new binary, both widths. Each log:

```
stopped after 300 frames
game frames 300, sound driver ticks 299
audio peak 504
```

`cmp` of `f00299.ppm`: `off identical`, `wide identical`.

Slot screen, copy of the save:

```
psii_headless_modern rom/psii.bin --sram COPY --menus modern --frames 4500 --every 200 --shot DIR \
  --press start@1300+5 --press down@1700+3 --press c@1760+8
```

```
stopped after 4500 frames
game frames 4500, sound driver ticks 4499
audio peak 10191
```

Frames 2000 through 4499 are 960×672 (the 3× Modern shot). Frame 2000 is the Load game picture described above.

Erase title, a fresh copy:

```
psii_headless_modern rom/psii.bin --sram COPY --menus modern --frames 2600 --shot DIR \
  --press start@1300+5 --press down@1700+3 --press down@1900+3 --press c@2100+8
```

```
stopped after 2600 frames
game frames 2600, sound driver ticks 2599
audio peak 9830
```

Frame 2599 is `Erase game` with the same four cards.

Field menu and the item list. The shared presses are start at 1300, down at 1700, C at 1760, then C at 2300, 2700, 3000, 3300, and 3600 to clear the intro script. Then:

```
psii_headless_modern rom/psii.bin --sram COPY --menus modern --frames 5600 --every 200 --shot DIR \
  <those presses> --press c@4200+8 --press c@4600+8 --press c@5000+8
```

```
stopped after 5600 frames
game frames 5600, sound driver ticks 5599
audio peak 11425
```

Frame 4400 is `Menu`. Frames 4800 and 5000 are `Items` with ROLF and NEI. Frames 5200, 5400, and 5599 are KNIFE, CARBONSUIT, SHOES.

Widescreen field, Original menus, old binary against new, same presses, 16:9. Frame 4499 has no window. Frame 4799 adds `--press c@4300+8`, which opens the field menu.

```
stopped after 4500 frames
game frames 4500, sound driver ticks 4499
audio peak 11145
stopped after 4800 frames
game frames 4800, sound driver ticks 4799
audio peak 11145
```

`cmp` of the clear pair printed `CLEAR_IDENTICAL`. `cmp` of the menu pair printed `DIM_DIFFER` at byte 16. The pixel samples are in section 2.

The owner's `<your save.sram>` after these runs:

```
89c7bd3c676c04199292a6a1d61c53a7e5360c2b3639e36b985ef7e8a3ab8f95
8192 bytes, mtime 2026-12-19 15:16:28.222495038 -0500
```

None of those commands were given that path.

## 4. What was not tested

- The SDL window was not opened. Launcher hover, click, right-click back, wheel, and `Back (Esc)` were not used. Mods, Saves, and Display > Menus were not clicked. The `>>` touch button was not pressed. A tap on a save card was not tried with a finger or a mouse; the queue is what `psii_modern_test` checks, and the SDL call compiled.
- No battle menu and no shop menu was on screen. Strength, techniques, equip, state, and order were not shot.
- No object was left of the camera, so no sprite was seen in the left bar.
- `--speed 4` was not a separate run. The headless runs above are 1x. The 4x queue note is the comment in `sound.c`.
- The stage 9 APK and AppImage were not rebuilt and were not launched. `tools/build_android.sh` was left as it is. An Android configure was not run.
- No person installed a pack or a patch through the file dialog. Zip unpack, the Android URI copy, and a failed `pthread_create` were not exercised.
- No published translation patch was applied. The data-only proof is still stage 10's synthetic IPS and `psii_patch_test`. A fan translation with different cull hooks was not built.
- `.7z` music packs and "save in dungeons" stay out of scope, as in stage 10.
