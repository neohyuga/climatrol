# PSII recomp, stage 9 (launcher, widescreen, cheats)

Local commits on `src/` (`main`), author `neohyuga <4462186+neohyuga@users.noreply.github.com>`. Nothing was pushed. The branch is 20 commits ahead of `origin/main` (14 at the end of stage 8, plus these 6). Scope taken from `handoff-stage9.md`. Nothing in `runtime/` or the PSIV tools was deleted. `runtime/` is not linked. `tools/build_android.sh` was not edited. `tools/emit.py`, `tools/resolve.py`, `tools/m68k.py`, `analysis/`, `psii/m68k.c`, the sound code, and the generated C were not edited. `psii/vdp.c` was edited only in the widescreen commit. `psii_headless` is still `--sram`-only; `--cheat` and `--wide` were added.

| Commit | Subject |
|---|---|
| `382cd5f` | Stage 9: remember widescreen, ROM, save folder, and cheat multipliers. |
| `cecdefb` | Stage 9: present 16:9 and 21:9 as a centred picture with plane margins. |
| `a48bcc1` | Stage 9: open a launcher and return to it from the game. |
| `ac5fb4e` | Stage 9: multiply a won battle's EXP and meseta once. |
| `db61f14` | Stage 9: pack Noto and its licence into the APK and the AppImage. |
| `2a49162` | Stage 9: document the launcher, widescreen, and cheats. |

The working tree is clean. This report sits next to the other reports, outside the git repo. The APK, the AppImage, and the signing key are not in git.

## 1. What changed

### `382cd5f` settings

`config.ini` keeps `width`, `height`, `fullscreen`, `integer_scale`, and `touch_opacity`, and adds `widescreen` (`off`, `16:9`, `21:9`), `rom_path`, `save_dir`, `exp_mult`, and `mst_mult` (only 1, 2, 3, 4, 8). A missing file or a rejected value leaves that field at its default: widescreen off, multipliers 1, empty paths. A path of 1024 characters or more, or one with a carriage return or line feed, is rejected. One writer in `settings.c` emits the whole file. Saving the window reloads the file first and then replaces only the window fields, so a window save does not drop the new keys.

| File | Change |
|---|---|
| `psii/settings.h`, `psii/settings.c` | The launcher config struct, the ini read and write, and the allowed widescreen and multiplier values. |
| `psii/userdir.h`, `psii/userdir.c` | A non-empty `save_dir` is created and used as `save_dir/psii.sram`, with no automatic copy of an old save. Android ignores the desktop `rom_path` and `save_dir` and uses the app files directory. |
| `psii/wincfg.h`, `psii/wincfg.c`, `psii/wincfg_test.c` | The window save goes through the shared writer. The old four keys plus `touch_opacity` still round-trip. |
| `CMakeLists.txt` | Builds the settings unit into the player. |

### `cecdefb` widescreen

The game still draws a 320-wide frame. Widescreen only changes the width of the picture the port presents.

| Mode | Presented width | Side margin each side |
|---|---|---|
| `off` | 320 (the old path) | none |
| `16:9` | 400 | 40 |
| `21:9` | 532 | 106 |

`off` does not assign the view width from `vdp_width()`. A 256-wide (H32) frame stays 256. Sprites are not given a wider per-line limit; they clip at the centre 320.

Plane margins are copied from the scrolled name table only when all of these are true: the mode is 16:9 or 21:9, the VDP is 320 wide, `game_screen` (byte at `$FFFFF600`) is Level (`$0C`) or Building (`$10`), and the words `paused_flag`, `window_index`, `window_active_flag`, and `demo_flag` are zero. Every other screen, and those two screens while a window, the pause flag, or a scripted scene is up, stays a centred 320 with a backdrop-coloured border.

PSIV's `widemap.c` does not apply here. There is no second map reader. The side bars are whatever tiles the name table already holds, so an edge can wrap, repeat, or be stale.

| File | Change |
|---|---|
| `psii/wide.h`, `psii/wide.c`, `psii/wide_test.c` | The mode, the output width, and the plane decision. The test calls the decision with plain numbers. |
| `psii/vdp.c`, `psii/vdp.h` | The presented frame can be 400 or 532 wide. The 320 path is the one widescreen off still takes. |
| `psii/frame.c` | Asks the wide module what to present after the game has drawn. |
| `psii/platform_sdl.c` | The window texture is already `VDP_MAX_W` wide. The config's widescreen value is applied. |
| `psii/platform_headless.c` | `--wide off`, `--wide 16:9`, and `--wide 21:9`. |
| `psii/settings.h` | The widescreen enum lives with the config. |
| `CMakeLists.txt` | Builds `wide.c` and `psii_wide_test`. |

### `a48bcc1` launcher

`psii` with no ROM argument opens the launcher. `psii ROM [SAVE]` still starts the game. `--launcher` opens the launcher even when a ROM is given, and does not replace `rom_path` until a new file is picked. `--play` skips the launcher when the configured ROM exists and passes the check, and no ROM was given. A bad configured ROM opens the launcher. `--launcher` wins over `--play`. `--help` lists all three. An explicit ROM that fails the check still exits 1.

On Android the launcher always opens. Start game is the first focused row.

Start game stays disabled, with a one-line reason, until the ROM is 786,432 bytes and the header checksum matches the byte-identical rebuild (SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231`). Confirm on a disabled row does nothing. The row can stay focused.

Desktop with no valid ROM opens on Settings, then Game. Otherwise it opens on Main. After a game, it opens on Main again.

| Page | Rows |
|---|---|
| Main | Start game, Settings, Quit |
| Settings | Game, Display, Cheats, About |
| Game | ROM, save folder |
| Display | Widescreen, integer scale, fullscreen on the desktop, touch opacity when a touchscreen is present |
| Cheats | EXP multiplier, meseta multiplier |
| About | The revision and a short credit line |
| Copy | Yes / No, only when a save-folder change has an old `psii.sram` and the new folder does not |

Choosing a ROM on the desktop stores the path. It does not copy the file. On Android the file is copied into the app files directory as `psii.bin`: write a temporary file, check it, then rename. A bad file is removed and the previous choice stays. Choosing a save folder never moves or deletes the old save. If the new folder has no `psii.sram` and the old one does, the launcher asks before copying, and the row says which file will be used. A save path on the command line locks that row for the run. On Android the save folder is the app files directory and cannot be chosen. Copy save writes `psii.sram` through the system save dialog (`SDL_ShowSaveFileDialog` and `psii_android_export_file`).

Keyboard: arrows move, and they may repeat. Enter or C confirms, and they do not repeat. Esc or X goes back, and they do not repeat. A pad uses the same faces as the game, through `psii_map_pad`: south goes back, east confirms. The stick and the d-pad repeat at about 200 ms. A finger-up activates a row when the finger moved less than about 12 pixels. A drag scrolls. Row height is clamped to 48–72. The layout is meant for a phone landscape near 2:1, a 320×224 picture scaled up, and a resized desktop window. Text is Noto, baked for ASCII 32–126, and readable at 960×672. The display safe area is respected.

Return to the launcher writes SRAM first, saves the config, clears the audio stream, unloads the cartridge, and allows Start again. The return is `longjmp` back to the launcher loop. Esc still quits: `quit()` saves and `exit`s. The return keys are F10 on the desktop, holding the physical gamepad Start for 1.5 seconds, and, when the touch controls are visible, a small MENU button. Keyboard Enter is not that hold. The on-screen Start button is not that hold. Android Back during a game keeps the stage 8 meaning: save, then `psii_android_move_to_back`. Android Back on the launcher goes up one page, or from Main saves and backgrounds. It does not quit the process.

`PSII_CYCLE=1` is an environment variable, not a `--help` flag. It starts the game, returns after 30 frames, and does that ten times.

| File | Change |
|---|---|
| `psii/menu.h`, `psii/menu.c`, `psii/menu_test.c` | The page model. No SDL. |
| `psii/launcher.h`, `psii/launcher.c` | Drawing, input, the font, and the file dialogs. |
| `psii/platform_sdl.c` | When to open the launcher, the return, and applying the config before `psii_load`. |
| `psii/run.h`, `psii/run.c` | `psii_unload`, and `psii_load` keeps the old cartridge when the new file fails the size or checksum check. |
| `psii/bus.c` | SRAM can be written on the way back to the launcher. |
| `psii/cycle_test.c` | Ten headless load / return trips. The given save is copied and is not written. |
| `psii/platform_android.h`, `psii/platform_android.c` | Export of a save file for the Copy save row. |
| `CMakeLists.txt` | Builds the launcher into the player and adds the menu and cycle tests. |

### `ac5fb4e` cheats

RAM only. The game's code is not patched. The two battle totals are multiplied once on the frame before the victory routine reads them, so the game's own split, message, level-up, and per-character cap all run on the larger numbers. `psii_cheat_apply` is the place a later cheat would hook. A save written while a cheat is on is a normal save. Nothing in the file is marked.

The hook is the end of `frame_run`, after the vblank interrupt and `platform_audio`. Autosave from `platform_frame` has already run for that frame, so the SRAM written on the award frame still has the pre-reward party. Both totals are scaled in the same call. 1x does not write RAM. The base line is printed once, inside the once-flag, including at 1x: `battle reward base: exp %u meseta %u`.

The window is `game_screen == $14` (battle), `battle_main_routine_index == 1` (fighting; 2 is flee), and `event_routine == 6` (`loc_F270`, the EXP step). The timer word at `$FFFFCC94` must be 0 or 1, which is when the game is about to pay. Event 7 (`loc_F308`) adds the meseta and is not scaled again. Leaving the window clears the once-flag. A timer above 1 does not clear it, and does not scale. Neifirst's special loss is event 5 (`loc_F24E`, enemy word `$100`) and is outside the window. Losing and the game-over path are outside it too.

Meseta is the long at `$FFFFCB34`. The game's battle path `add.l`s it into `money_owned` (`$FFFFC620`) with no cap. The scale writes only the gain long. If money is already at or above 99,999,999 the gain is 0. Otherwise the gain is `min(base * mult, 99999999 - money)`. Money is never decreased. The multiply is a `uint64_t`, so the long does not wrap.

EXP is the long at `$FFFFCB30`. It is clamped to `$98967F` (9,999,999). `loc_F27E` then `divu.w`s that pool by the living count, so a quotient that does not fit in 16 bits is not a legal payout. When the living count is greater than 0 the scaled pool is also clamped to `living * 65536 - 1`. The party word at `$FFFFC600` is a `dbf` count (stored value is members minus one). The loop runs that many plus one, capped at 8, and counts a character whose HP word is non-zero. With a real party of at most 8 the divide cap is at most 524,287, which is tighter than 9,999,999. The `$98967F` cap is the one that applies when the living count is 0, which is also when the game skips the divide.

| File | Change |
|---|---|
| `psii/cheats.h`, `psii/cheats.c` | The multipliers, the once-flag, and the scale. |
| `psii/cheat_test.c` | Sets the RAM words and checks the results. It does not link the rest of the player. |
| `psii/frame.c` | Calls `psii_cheat_apply` at the end of the frame. |
| `psii/run.c` | `psii_cheat_reset` clears the once-flag on load. It does not reset the multipliers. |
| `psii/platform_sdl.c` | The Cheats page values are applied in `boot_game` before `psii_load`. |
| `psii/platform_headless.c` | `--cheat exp=N` and `--cheat mst=N`. A bad N exits 2. `--sram` is unchanged. |
| `CMakeLists.txt` | `cheats.c` is in `psii_hw`. `psii_cheat_test` links the cheat unit alone. |

### `db61f14` packages

| File | Change |
|---|---|
| `packaging/build-apk.sh` | Copies `NotoSans-Regular.ttf` and `OFL.txt` into the APK assets. After `apksigner verify`, the script fails if the APK contains a ROM, a save, or generated C, or if the font or the OFL text is missing. The keystore is still `~/.psii-keys/psii.jks`, alias `psii`. |
| `packaging/build-appimage.sh` | linuxdeploy deploys the executable, then the script copies the font and `OFL.txt` to `usr/share/psii-recomp/`, refuses a ROM, a save, or generated C in the AppDir, then packs the image. |
| `psii/launcher.c` | `file_bytes` is the desktop font reader. It is not compiled for Android, where the font comes from `SDL_LoadFile`. The Android NDK build treats an unused static as an error. |

### `2a49162` README

The PSII half of `src/README.md` now describes the launcher, the keys, the new config fields, the widescreen limits, the cheats, and the font licence. The sentence "The Noto fonts are not included." is gone. Noto Sans Regular (SIL OFL 1.1) and stb_truetype (public domain) are listed with the other things the APK ships. Bold stays in `res/fonts/` and is not packed. The AppImage paragraph says the regular face and `OFL.txt` are under `usr/share/psii-recomp/`. The diff stops above the `# PSIV Recomp` heading. That half was not edited.

## 2. Launcher, controls, flags, and paths

Desktop config: `$XDG_CONFIG_HOME/psii-recomp/config.ini`, or `~/.config/psii-recomp/config.ini`.

Desktop save, when `save_dir` is empty: `$XDG_DATA_HOME/psii-recomp/psii.sram`, or `~/.local/share/psii-recomp/psii.sram`. If that file is missing and `<rom>.sram` is 8,192 or 16,384 bytes, it is copied once. A chosen `save_dir` is not filled that way.

Android: the ROM (`psii.bin`), the save (`psii.sram`), and `config.ini` are in the app's private files directory. The desktop paths in a copied ini are ignored.

Game keys: arrows, Z/X/C for A/B/C, Enter for Start, Esc quits, F10 returns to the launcher, F11 toggles fullscreen. Hold the gamepad Start for 1.5 seconds, or press MENU when the touch controls are up, to return. West is A, south is B, east is C.

Flags:

- `--fullscreen`, `--windowed`, `--scale N` (1 to 8) override the window for that run.
- `--launcher`, `--play`, as above.
- `--help`.
- Headless: `--frames`, `--press`, `--fuzz`, `--shot`, `--wav`, `--sram`, `--wide`, `--cheat exp=N`, `--cheat mst=N`.

## 3. Widescreen findings

Checked while building the widescreen step, on the owner's save copied aside. Widescreen off matches the old 320-wide frames. A short run with widescreen off had audio peak 9830 both times.

What was on screen:

- The title and the intro are a centred 320 with solid black bars. The backdrop colour there is black.
- A building interior enables the plane bars, and the name table outside the centre 320 is empty, so the bars are a solid backdrop.
- Paseo (Level, screen `$0C`) shows neighbouring name-table tiles in both the 40-pixel bars and the 106-pixel bars. On that view they line up with the centre. After a short walk the 21:9 bars still look like town tiles.
- Opening the field item menu forces the pillarbox, because `window_active_flag` is set. `demo_flag` stayed 0 on the views that were logged.
- Sprites were not drawn in the side span.
- H32 does not widen.
- A battle, a dungeon, and the Motavia overworld were not reached.

What is not solved: the bars are the scrolled name table, not a wider map. Another town, or the same town after a scroll that the name table did not fill, can wrap or show a stale strip. A numeric "seam" between the centre and the bar is high even in the middle of the picture (about 85) because the art is hard-edged pixels, so that number does not by itself mean a broken join. This Paseo view happened to stay coherent out to 106 pixels.

## 4. Cheats

The same-seed played battle the handoff asked for was not reached. No fuzz run printed a `battle reward` line, including the 40,000-frame default fuzz below. The proof is `psii_cheat_test`, which writes the battle RAM and calls `psii_cheat_apply`.

The test's own summary lines:

```
reward 1x: exp 100 meseta 40
reward 4x: exp 400 meseta 160
```

Also checked in that program, all of which passed (`cheat ok`):

- 1x leaves the RAM bytes unchanged, twice.
- 4x writes EXP 400 and meseta 160. A second apply in the same window does not write again. Only the eight bytes at `$FFFFCB30` change.
- Leaving the window (event 7) and entering it again scales a second time (1,600 and 640 from the already scaled base in that case).
- Timer 2 does not scale. Timer 1 then does.
- A non-battle screen, routine index 2, and event 5 with the enemy word `$100` do not scale.
- Living count 0, base 3,000,000 times 8, becomes `$98967F`.
- Four living (party word 3), the same base times 8, becomes 262,143 (`4 * 65536 - 1`).
- One living, base 20,000 times 8, becomes 65,535.
- Money 99,999,990 and base 20 times 4 becomes a gain of 9. Money already at the cap becomes a gain of 0. Money 0 and base `$40000000` times 8 becomes a gain of 99,999,999, and money stays 0.
- EXP times 2 and meseta times 3 on the 100 / 40 base become 200 and 120.
- `psii_cheat_set_exp(7)`, `set_exp(0)`, and `set_mst(5)` are rejected.

`--cheat exp=9` on `psii_headless` exits 2 and prints `cheat is exp=N or mst=N, with N one of 1, 2, 3, 4, 8`. A 600-frame run with each of 1, 2, 3, 4, and 8, on a copy of the save, printed no `FATAL`. Frame 399 of a default run and of `--cheat exp=1 --cheat mst=1` was a byte-identical PPM, and that 1x run printed no `battle reward` line on the logo.

## 5. What was tested, and what was not

Tested on the PC, this session, from `src/`, after the cheat hook was in `frame_run`:

- `psii_cycle_test rom/psii.bin` on a copy of the save: `cycle 1` through `cycle 10`, then `cycle ok`. The copy was removed.
- `PSII_CYCLE=1` with `SDL_VIDEODRIVER=dummy` and `SDL_AUDIODRIVER=dummy`, XDG pointed at `/tmp`, `psii rom/psii.bin /tmp/psii-sdl-cycle.sram`: ten `cycle N` lines, then `cycle ok`. The user's config directory was not used.
- `psii_cheat_test` → the two reward lines and `cheat ok`.
- `psii_menu_test` → `menu ok`.
- `psii_save_test rom/psii.bin` on a copy of the save → `path checks ok`, `atomic write ok`, `continue loaded the save at frame 1900`, `in-game save ok`.
- `psii_headless` on a fresh copy, `--sram` that copy, `--press start@1300+5 --press down@1700+3 --press c@1760+5 --fuzz 1 2000 --frames 40000`. Output was `stopped after 40000 frames` and `audio peak 19495`. No `FATAL` line. The copy was removed. The owner's `../save.sram` was still 8,192 bytes, mtime unchanged, and `sha256sum -c` matched `89c7bd3c676c04199292a6a1d61c53a7e5360c2b3639e36b985ef7e8a3ab8f95`.
- `python tools/build_disasm.py` → `OK: byte-identical (0711080e968490a6b8c5fafbb9db3e62ba597231)`.
- `python tools/validate_decoder.py` → decode, length, mnemonic, and bytes each `19261/19261 ok, 0 failed`.
- `packaging/build-apk.sh` and `packaging/build-appimage.sh` both exited 0 on the final tree. `apksigner verify` passed (v2 and v3, one signer). `aapt dump badging` and `unzip -l` were run on the APK. The AppImage was extracted and contains the font and `OFL.txt`.

`libmain.so` in the APK is a stripped ELF aarch64 for Android 24, NDK r27d, and exports `SDL_main`, `psii_android_copy_uri`, `psii_android_export_file`, `psii_android_move_to_back`, and `psii_set_storage_root`. `classes.dex` contains `PsiiActivity` and does not contain `PsivActivity` or `psilok`. `aapt dump permissions` lists no `uses-permission` entries.

The APK was not run. `adb devices` listed no phone and no emulator. There is no screenshot and no logcat. Stage 8's APK was also never run on a device, and no APK bug was reported, so that override did not apply. Nothing here is evidence that the launcher works on hardware.

Also untested this stage: touch feel, a real gamepad, a real display, display cutouts, 90/120 Hz pacing, any Android version other than the SDK that compiled the APK, drag-and-drop onto the desktop window, launching the AppImage as a desktop session, a played battle with the multipliers on, and a battle, dungeon, or world-map widescreen shot. `psii_wide_test` passed when the widescreen commit was made; it was not re-run after later commits, and those commits do not change `wide.c`.

The 40,000-frame fuzz above is the default multipliers. It did not reach an award, so it is not the 4x comparison. The 4x numbers are the RAM test in section 4.

## 6. Packages

`src/dist/psii-recomp-arm64.apk`, 4,560,202 bytes. Signed with APK Signature Scheme v2 and v3. v1 and v4 are not used. `git check-ignore` matches `dist/`.

`aapt dump badging`:

- package `local.psii.recomp`, versionCode `26122003`, versionName `2a49162`
- minSdk 24, targetSdk 35, compileSdk 35
- label `PSII Recomp`, debuggable, game
- launchable activity `local.psii.recomp.PsiiActivity`
- native-code `arm64-v8a`

Version name is `git rev-parse --short HEAD` at package time, which is the README commit. The about line in the binary is the 12-character revision from the same configure, `2a49162364cd`. Version code is the UTC hour `yymmddHH`, or one above `build/android/last-version-code` when that hour was already used. An earlier build in the same UTC hour took `26122002`. This file is `26122003`. The key is the stage 8 key.

`unzip -l` (19 entries). Native libraries, stored:

- `lib/arm64-v8a/libSDL3.so` — 2,391,200 bytes
- `lib/arm64-v8a/libmain.so` — 1,742,344 bytes

Assets:

- `assets/LICENSE-GPL-3.0.txt` — this port, GPL-3.0
- `assets/LICENSE-SDL3.txt` — SDL 3.4.22, zlib
- `assets/LICENSE-chips.txt` — Andre Weissflog's chips (`z80.h`), zlib
- `assets/LICENSE-ymfm.txt` — Aaron Giles's ymfm, BSD-3-Clause
- `assets/NotoSans-Regular.ttf` — 621,572 bytes, SIL OFL 1.1
- `assets/OFL.txt` — 4,221 bytes

No `psii.bin`, no `save.sram`, no `psii_NN.c`. Noto Sans Bold is not in the APK. stb_truetype is compiled into `libmain.so`; its header is public domain and is not a separate asset. `third_party/stb/stb_truetype.h` stays untracked.

`src/dist/psii-recomp-x86_64.AppImage`, 3,152,376 bytes. The squashfs has six files: the `psii` binary, `libSDL3.so.0`, the desktop file, the icon, `usr/share/psii-recomp/NotoSans-Regular.ttf`, and `OFL.txt`. No ROM and no generated C.

Install, from `src/`, when a device is attached:

```
bash packaging/build-apk.sh third_party/SDL3-3.4.22
adb install -r dist/psii-recomp-arm64.apk
```

The first screen is the launcher, not the old one-shot picker. Start game stays disabled until a ROM of the right size and checksum is chosen. On Android that choice is copied to `files/psii.bin`. The save is `files/psii.sram`. Back on Main saves and leaves the app in the background. This build is debuggable, and backup is off, so the save can still be pulled with:

```
adb exec-out run-as local.psii.recomp cat files/psii.sram > psii.sram
```

Keep `~/.psii-keys/psii.jks` and `~/.psii-keys/psii.pass`. A later APK installs over this one only if it is signed with that key.

## 7. Open questions

- The APK and the AppImage were not launched. Touch rows, the Android ROM copy, Copy save, and Back-to-background are implemented and untried on a device.
- A won battle was not played under the multipliers. The 100 → 400 and 40 → 160 figures are from the RAM test, with the same inputs the victory routine reads. A scripted fight that reaches event 6 would be the check that the game then splits and displays those totals.
- The 16-bit divide clamp binds before the 9,999,999 cap whenever anyone is alive. A party of 8 cannot be paid more than 524,287 EXP in one battle through this hook. That is the game's `divu.w`, not an extra gameplay cap.
- Town and building bars can disagree with the centre after a scroll the name table did not cover. Whether that is acceptable, or whether those screens should pillarbox instead, is an owner call. Battle and menus already pillarbox.
- `psii_headless` still writes a save only when `--sram` is passed. A fuzz run cannot reach the XDG save. That is unchanged from stage 7.
- Other cheats (HP, TP, no random battles, a money editor, weak enemies) are not in this stage. They would be further rows that call into `psii_cheat_apply` or a neighbour of it, still as RAM edits.
