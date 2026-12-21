# Handoff, stage 11: finish the Modern menus, close the untested gaps

Read this first: **`src/runtime/` is not part of the PSII build.** It is PSIV code, kept as a reference to port from. The PSII program is `src/psii/`. Handoffs and reports live in the parent directory, outside the git repo in `src/`. Do not commit or publish ROMs, patched ROMs, or music files. Do not touch `save.sram` in the parent directory: run tests on a copy and compare `sha256sum` (the stage 10 report has the expected hash, `89c7bd3c...8f95`).

## State at the end of stage 10

The `src/` tree is clean. `HEAD` is `0557be5`. Four commits came after stage 9, and the stage 10 report (`HANDOFF-REPORT-stage10.md`) covers only the first of them:

| Commit | What |
|---|---|
| `d923500` | Widescreen: margins drawn from the map, sprites shown in them. |
| `8963ed1` | Stage 10: Mods page, Saves page, music packs, IPS/BPS applier, save dates in `<save>.times`. |
| `f44cd30` | Fast forward at 1x, 2x, 4x (Tab, pad right shoulder, `>>` on touch). The sound driver is skipped on hidden frames so music stays at real time. Buildings are a centred 320 with a black border. |
| `0557be5` | Display > Menus: Original (default) or Modern. Modern draws the save-slot window (`Win_SaveSlots`, window id `$25`) as four cards over the picture, with dates, newest in green. |

The report does not describe the last three commits, so read their messages and `src/TODO.md` before you start. `TODO.md` is the live list and is the source for the tasks below.

How Modern menus work, so you can extend them: `psii/modern.c` finds the open window in `Window_draw_cache` and the cursor at `$DE50`. `psii/modern_draw.c` and `psii/uifont.c` draw over the picture. The game keeps running its own window and input, and nothing is written to it. `psii_headless_modern --menus modern` writes screenshots with the menu drawn, using a software renderer and no display. That is the way to check a new menu without a window.

## Task 1: more Modern menus

Only the save slots are done. Still the game's own: the field menu (ITEM, STATE, TECH, STRNG, EQP and their sub-windows), shops, battle menus, name entry, the Library. Do them one window at a time, in this order of value: field menu, battle menus, shops. For each:

1. Find its window id in `Window_draw_cache` (see how `modern.c` does it for `$25`).
2. Read what it shows from RAM (party, items, techniques, meseta). Take addresses from `ps2disasm/ps2.asm` labels, not guesses.
3. Draw over it in `modern_draw.c`. Add a screenshot case to `psii_headless_modern` and a check in `modern_test.c`.
4. Original must stay byte-identical to a build without this work. Verify with a picture compare, as stage 10 did for Mods off.

Smaller items from `TODO.md`:

- Portraits on the save cards. The ROM has them. PSIV's `runtime/panels.c` shows how it reads them.
- Tapping a card on a touch screen. Now only the game's cursor chooses (D-pad and C).
- The Modern slot screen has no title for Erase and shows the same cards as Load.

## Task 2: widescreen gaps

- In the field, opening a menu turns both bars black. Keeping the map in the bars and dimming it is better. Decide dim or fade, and check how Modern menus sit over the bars.
- Buildings are a centred 320 with a black border. A building that scrolls would not get bars.
- Overworld and dungeons were seen only in passing. No object was ever left of the camera in the test runs, so the left margin sprites were never exercised. Find a scene that does it, or construct one in the headless run.
- A fan translation build with different code at the hooks falls back to no sprite widening. Note it; do not fix it unless a real patch needs it.

## Task 3: fast forward

- Not saved, and no launcher setting. Add a setting if the owner wants it.
- A held-key version (hold Tab, as in PSIV) is not there.
- A sound effect the game queues twice between two driver runs can be dropped at 4x. Decide whether that matters before spending time on it.

## Task 4: the untested list (do not skip)

Stage 10 and later commits passed unit tests and headless runs. Nobody has run any of this in a window or on a device:

- The SDL window: launcher mouse input (hover, click, right click back, wheel, `Back (Esc)` label), the Mods and Saves pages, Display > Menus, the `>>` touch button.
- The stage 9 APK and AppImage in `src/dist/` were not rebuilt for stages 10 or later, and were never launched on a device. Rebuilding may fail: `find_package(ZLIB REQUIRED)` succeeds on the desktop, but an Android configure was never run, and an NDK with `libz` and no CMake package file would stop it. `tools/build_android.sh` was left alone.
- File-dialog installs of a music pack or a patch, zip unpack, the Android URI copy, and a failed `pthread_create` fallback were not exercised in a real run.
- No published translation patch was applied. The proof is a synthetic IPS. No PSII fan translation exists in the tree as a data-only patch, and JA and PT ROMs differ in code, so they are not offered. If a real `.ips` or `.bps` turns up, run it through the applier first.

If you cannot open a window or a device, say so in the report. Do not claim these work.

## Out of scope

- "Save in dungeons": dropped in stage 10. The game has no dungeon save test to override.
- `.7z` music packs.
- A second compiled edition for a code-changing translation. That is a separate, larger job.

## Sign-off

- `psii_menu_test`, `psii_wincfg_test`, `psii_patch_test`, `psii_slots_test`, `psii_modern_test`, `psii_wide_test` all build and pass. Use the target names in `src/CMakeLists.txt`.
- A headless run with `--frames` set ends with no `FATAL`.
- Original menus produce pictures byte-identical to the previous commit for the same run.
- `save.sram` hash unchanged.
- Write `HANDOFF-REPORT-stage11.md` in the parent directory: what changed, what was tested with the exact commands, and what was not tested.
