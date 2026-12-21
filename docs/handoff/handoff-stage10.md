# Handoff, stage 10: a Mods page (translations, music packs), a Load screen with dates

Read this first: **`src/runtime/` is not part of the PSII build.** It holds PSIV Recomp code (`main_sdl.c`, `music.c`, `translate.c`, `ipsimport.c`, `cart.h`, `un7z.c`, `unzip.c` and more) that `CMakeLists.txt` never compiles. The PSII program is `src/psii/` (`launcher.c`, `menu.c`, `settings.c`, `platform_sdl.c`, `sound.c`, `cheats.c`). Use the `runtime/` files as a **reference to port from**, not as working code. In PSIV, the Mods code is in `main_sdl.c` around `mods_enter` and `mods_open`, the music pack is `music.c`/`music.h`, and the translation editions are `cart.h` and `ipsimport.c`.

An earlier note in this session said these features already existed. That was wrong: it came from reading the unbuilt PSIV files.

Do not commit or publish ROMs, patched ROMs, or music files.

## Done already this session (check it first)

The launcher ignored the mouse completely. Only touch events (`SDL_EVENT_FINGER_*`) were handled, so the Back button and every row were unclickable on Linux. In `psii/launcher.c`:

- Mouse hover now sets the focused row and lights Back.
- A left click acts like a tap, a right click goes back, and the wheel moves the focus.
- Touch-synthesized mouse events are skipped (`SDL_TOUCH_MOUSEID`).
- Back reads "Back (Esc)" on desktop and "Back" on Android.
- It builds. It has not been clicked through by a person. `psii_menu_test` passes.

## Task 1: a Mods page (translations and music packs)

Add `PSII_PAGE_MODS` to the launcher (`psii/menu.h` pages and rows, `psii/menu.c` to build rows, `psii/launcher.c` to draw and act). Put a "Mods" row on the main page between Start game and Settings, as PSIV does. Keep `menu.c` free of SDL, as it is now, so `psii_menu_test` can cover it.

The page needs two sections: **Music** and **Translations**. It should pick from what is installed and let the player switch each one on or off. A "Add from file..." action uses the same file dialog as Pick ROM (`SDL_ShowOpenFileDialog`, see `PSII_ACT_PICK_ROM`).

### 1a. Music pack

PSIV's behaviour, from `runtime/music.h`:

- WAVs (16/24/32-bit PCM or float, any rate, mono or stereo) in `music/`, named by song ID in hex. `music.ini` can map names and give loop points, start and gain. A WAV's own `smpl` loop is honoured.
- The file starts when the game starts the song, follows its fade-outs and pauses, and stops when the game stops or changes the song. The chip still plays the sound effects.
- The loop seam is blended over 15 ms so it does not click.

PSII differences to work out first:

- The sound engine is **68000 code in the ROM** writing the YM2612 and PSG directly (see `psii/sound.h`). It is not a Z80 driver. So the hook that learns "song N started / stopped / fading" must be found in the game's song-request routine in `ps2disasm/ps2.asm`. Look for the sound-queue write and the fade/stop commands, then hook where the port can see the song ID. Use the disassembly labels, not guessed addresses.
- Mixing goes through `sound_end_frame` in `psii/sound.c`. Add the file's samples there, resampled to `SOUND_RATE` (53267 Hz), and mute the music channels while a file plays.
- Add a log switch like PSIV's `PSIV_MUSIC_LOG=1` that prints each song's ID and name, so people can name their files. Take the names from the disassembly's sound labels.
- Read the files on a thread of their own, so a large WAV does not stall a frame.
- Android: the folder must be inside the app's files directory (`psii_set_storage_root`, `userdir.c`). Installing a pack there needs the file picker, since the app has no storage permission.
- Settings: an on/off in `settings.c`, saved with the others, and never applied while the Mods page says off.

Pack format to accept: a folder or a `.zip` of WAVs (`runtime/unzip.c` shows how PSIV unpacks one). Leave `.7z` out unless it is cheap.

### 1b. Translations

PSIV builds an edition from the USA ROM plus a fan IPS/BPS patch, but its recompiled code only matches if the patch changes data and not code. PSIV solves it by compiling a program for each edition (`cart.h`). PSII's `psii_NN.c` files are generated from one ROM, so:

1. Add IPS and BPS appliers (`runtime/ipsimport.c` has an IPS one) and verify the result: size, and the checksum of the original ROM before patching.
2. Decide per patch whether it is **data-only**. Get the code ranges from the analysis (`tools/`, `resolve.py` output, the function map) and refuse a patch that writes inside them, with a plain message ("This patch changes the game's code and needs its own build"). A text-only translation should pass.
3. Run the patched ROM in the same recompiled program, as PSII already does for the `rom/psii.bin` it is given.
4. The ROM check (`psii_rom_check`) today accepts only known sizes and checksums. Patched ROMs need a path that records which patch made them, so the check does not reject them and Continue still finds the right save.
5. Keep saves separate per edition, so a translation does not read an English save by accident. Look at `userdir.c` for the save path rules.

If step 2 shows no available translation is data-only, stop and report that rather than building an edition pipeline. That is a separate, larger job.

Also check the disassembly's four builds (`ps2disasm/chkbitperfect_en01/en02/ja/pt.bat`). They mean the Japanese and Portuguese releases may already be reachable through the same mechanism, but only if their code matches what is compiled in. Verify with the checksums before offering them.

### Tests and sign-off

- `psii_menu_test` gains rows for the new page.
- A headless run with a music pack and a data-only translation, with `--frames` set, and no `FATAL`.
- A second run with Mods off must produce a byte-identical picture to a run with no mods installed.
- Do not claim the APK or AppImage works until someone has launched it. Say what was not tested.

## Task 2: dates on the saves, and the latest in green

This is **not as small as it sounds** in PSII, so read this before starting.

The game's save slots are a window the game draws itself (`Win_SaveSlots`, `ps2disasm/ps2.asm:26036`), in the 8 KB battery RAM. The cartridge stores no date or time, and the window has no room for one. So the date cannot go in the game's own screen without changing the game.

A workable design, kept entirely in the port:

1. A small **sidecar file** beside the save (for example `psii.sram.times`), one record per slot: the time the slot's bytes last changed.
2. After each frame in which `bus_sram_dirty` was set, compare each slot's region with the copy from the last time, and stamp the slots that changed. Find the slot layout and checksum in `ps2.asm` and in `src/docs/PLAN.md` ("slot checksum: 16-bit sum of..." at about line 239).
3. Show the times on a **new launcher page**, "Saves" or "Load game", listing each slot with its date and time, and its party or location if that can be read from the slot cheaply. The newest slot is drawn in green text (use the `draw_text` colour arguments in `launcher.c`).
4. The page is read-only at first: it shows the slots and highlights the newest. Loading a chosen slot from the launcher is a follow-up.

Constraints:

- If a save already exists and no sidecar does, show "unknown" for the date. Never invent one, and never fall back to the file's modification time for a slot.
- A sidecar problem must never stop the game from starting or saving. Fail quietly and log.
- The owner's `save.sram` must be unchanged by tests: run on a copy and compare `sha256sum`, as the stage 9 report did.

Do task 2 only after task 1's page structure exists, because it reuses the same launcher page machinery.

## Task 3 (optional, only after 1 and 2): Save in dungeons

PSIV has it (`enhance.save_dungeons`, `main_sdl.c` `save_dungeons_watch`): while the Start menu is open, the port lends the game a zero in a byte the game tests before allowing Save underground, then restores it. PSII's addresses differ and the game may not have the same check. Start by finding out whether PSII's Save is refused in dungeons at all, and by which test, in `ps2.asm`. If it is not, drop this task. If it is, copy the pattern as a Cheats-page option, default off, as `cheats.c` already does RAM edits between frames.

## What is still unknown

- Whether a PSII fan translation exists as a data-only patch. This decides how much of Task 1b is real.
- Which game routine announces a song, in PSII. Task 1a starts there.
- Whether the Back-button fix feels right on a real desktop. It was built, not clicked.
- The APK and AppImage from stage 9 still need a real device run.
