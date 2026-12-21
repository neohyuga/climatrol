# PSII recomp, stage 8 (Android arm64 APK)

Local commits on `src/` (`main`), author `neohyuga <4462186+neohyuga@users.noreply.github.com>`. Nothing was pushed. The branch is 14 commits ahead of `origin/main`. Scope taken from `handoff-stage8.md`: an arm64 side-load that asks for the ROM once, shows touch controls, and saves in the app's private files directory. Nothing in `runtime/` or the PSIV tools was deleted. `tools/build_android.sh` was not edited. `tools/emit.py`, `tools/resolve.py`, `tools/m68k.py`, `analysis/`, `psii/m68k.c`, `psii/vdp.c`, the sound code, the generated C, and `psii_headless`'s source were not edited. `psii_headless` is still `--sram`-only.

| Commit | Subject |
|---|---|
| `6dae169` | Stage 8: build libmain.so for Android arm64. |
| `6ae8bac` | Stage 8: give Android a files directory, a ROM picker, and lifecycle saves. |
| `e3fda92` | Stage 8: add on-screen touch controls. |
| `838af63` | Stage 8: package a side-loaded arm64 APK. |

The working tree is clean. This report sits next to the other reports, outside the git repo. The APK and the signing key are not in git.

## 1. What changed

### `6dae169` native library

| File | Change |
|---|---|
| `CMakeLists.txt` | When `ANDROID` is set, the SDL front end is a shared library named `main` (`libmain.so`) instead of the `psii` executable. It links `psii_hw`, `psii_code`, and SDL3, with `LINKER_LANGUAGE` CXX because ymfm is C++. The desktop executable is unchanged. |
| `psii/platform_sdl.c` | Includes `SDL_main.h` once. On Android the function is exported as `SDL_main`. On Linux the symbol stays `main`. |

Checked: desktop `nm` shows `T main`. `libmain.so` is ELF aarch64, Android 24, NDK r27d, and exports `SDL_main`. The generated C was already built; this step did not repeat a clean compile of those sources.

### `6ae8bac` files, picker, lifecycle, picture

| File | Change |
|---|---|
| `psii/userdir.h`, `psii/userdir.c` | On Android, `psii_set_storage_root` sets the directory both the data and config helpers return. There is no extra `psii-recomp` segment. The Linux XDG and `$HOME` paths are in the `#else` and were left as they were. |
| `psii/platform_android.h`, `psii/platform_android.c` | Copies a `content://` URI with `SDL_IOFromFile` into a buffer capped at 2 MB, then `psii_write_atomic`. Back calls `Activity.moveTaskToBack(true)` through JNI and deletes the local ref. |
| `psii/platform_sdl.c` | Android `main` ignores argv. Orientation and the back-button hint are set before `SDL_Init`. The game window is fullscreen. A missing or wrong image draws a message and opens `SDL_ShowOpenFileDialog`. Lifecycle is an event watch. The picture is drawn into a safe-area-sized target, then blitted into the safe rect. Android audio drops the oldest queued bytes down to about two frames instead of clearing the stream. |
| `CMakeLists.txt` | Adds `platform_android.c` to the Android library. |
| `README.md` | Short note on the Android files directory, the picker, and Back. |

The message names SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231` and 786,432 bytes, and says the phone does not convert a raw dump. The size is checked before `psii_load`. A file that passes the size check and fails the header checksum still leaks one allocation inside `psii_load`; `run.c` was not changed.

### `e3fda92` touch

| File | Change |
|---|---|
| `psii/touch.h`, `psii/touch.c` | Layout and hit test. Side bars when the window is wider than 320:224 and both bars are at least 96 units; otherwise the same controls sit on the picture. Hit tests are half-open. Several fingers are OR-ed. Opacity clamps to 0..1, default 0.65. |
| `psii/touch_test.c` | Headless mapping test, linked as `psii_touch_test`. |
| `psii/wincfg.h`, `psii/wincfg.c`, `psii/wincfg_test.c` | Fifth key `touch_opacity`, 0 to 100, default 65, loaded and written. |
| `psii/platform_sdl.c` | Finger events are stored normalized, converted to output pixels after the picture's presentation is known, and OR-ed with the keyboard and the gamepad. Controls are drawn in that same pixel space and the frame is presented once. |
| `CMakeLists.txt` | Builds `touch.c` into the player and adds the test. |
| `README.md` | Touch paragraph, and `touch_opacity` in the config key list. |

A desktop run that saves the window now writes `touch_opacity` into `config.ini`. A file that omits the key still loads as 65. The other four keys are unchanged.

### `838af63` package

| File | Change |
|---|---|
| `packaging/build-apk.sh` | New. arm64 APK, build-tools 35.0.1, platform android-35, minSdk 24, targetSdk 35. Output `dist/psii-recomp-arm64.apk`. |
| `android/AndroidManifest.xml` | Package `local.psii.recomp`, activity `.PsiiActivity`, `sensorLandscape`, no permissions, `allowBackup="false"`, `extractNativeLibs="true"`, `debuggable="true"`, cutout `shortEdges`. |
| `android/java/local/psii/recomp/PsiiActivity.java` | Extends `SDLActivity`. `getLibraries()` returns `SDL3` then `main`. Immersive sticky uses `WindowInsetsController` on API 30+ and `SYSTEM_UI_FLAG_IMMERSIVE_STICKY` below. |
| `android/res/values/strings.xml` | App name `PSII Recomp`. |
| `android/res/values/styles.xml` | Cutout mode `shortEdges` on the black fullscreen theme. |
| `android/res/mipmap-*/ic_launcher.png` | Replaced with 48, 72, 96, 144, and 192 pixel scales of `packaging/psii-recomp.png`. |
| `.gitignore` | `*.apk`, `*.jks`, `*.pass`. `build/`, `dist/`, and `third_party/` were already ignored. |
| `README.md` | Build command, package id, keystore path, and the licences inside the APK. |

`android/java/com/psilok/psiv/PsivActivity.java` is still in the tree. The new script does not compile it. `tools/build_android.sh` still builds the PSIV package and was not modified.

`git check-ignore` matches `dist/psii-recomp-arm64.apk`, `*.apk`, `*.jks`, and `*.pass`. The keystore is `~/.psii-keys/psii.jks`, alias `psii`, dname `CN=PSII Recomp, O=Local`, with the password in `~/.psii-keys/psii.pass`. Both are mode 600. Keep them: an update installs only over this key.

Before each commit, `git ls-tree -r -l HEAD` still tops out at the existing Noto fonts and `runtime/launcher_logo.h` (1,071,632 bytes). Nothing near a 786,432-byte ROM was added.

## 2. How the Android build behaves

Package id `local.psii.recomp`, app name `PSII Recomp`, activity `local.psii.recomp.PsiiActivity`. One ABI, `arm64-v8a`. minSdk 24, targetSdk 35, compile SDK 35. The build is debuggable so `run-as` works. `allowBackup` is false. There is no `INTERNET` permission and no `VIBRATE` permission.

Files live in the directory from `SDL_GetAndroidInternalStoragePath()`:

- `psii.bin` — the image, copied once from the picker
- `psii.sram` — 8 KB packed save, same writer as the desktop
- `config.ini` — `width`, `height`, `fullscreen`, `integer_scale`, `touch_opacity`

First launch creates a fullscreen landscape window, draws the message, and opens the system picker. Filters are `bin`/`md` and all files. The chosen URI is copied immediately, because a `content://` grant does not have to last. The copy stops at 2 MB. Anything other than exactly 786,432 bytes is refused before `psii_load`. A wrong file shows the message again. Cancelling the picker waits for a tap, then opens it again. A raw dump is not converted on the phone. Produce `rom/psii.bin` on the PC with `tools/prepare_rom.py` and copy that file across.

The picture stays 320×224. It is letterboxed, or integer-scaled when `integer_scale` is 1, inside the display safe area. The manifest, the theme, and the activity ask for cutout mode `shortEdges`. SDL's fullscreen handler, on API 30 and newer, later sets the cutout mode to `ALWAYS`. Either way the picture is inset with `SDL_GetWindowSafeArea`.

Touch controls are a D-pad on the left and A, B, C, and Start on the right. They sit in the black bars when those bars are at least 96 pixels, and on the picture otherwise. They show when a touchscreen is present and no gamepad is the active input. A gamepad button or a stick outside the 8,000 dead zone hides them until the next finger. A physical key hides them for four seconds. Android Back does not count as that key: it saves SRAM and the window config, then moves the task to the background. It does not quit. Keyboard, gamepad, and touch are OR-ed into the same pad bits (west = A, south = B, east = C, Start = Start).

Leaving the foreground saves SRAM and the window config and pauses audio. Coming back clears the audio stream and resumes. While paused, the frame loop waits on events. The desktop audio path still clears the whole stream when the queue passes about 100 ms. The Android path drops the oldest bytes until about two frames remain.

Version code is the UTC hour `yymmddHH`, or one above the last code recorded in `build/android/last-version-code`. Version name is `git rev-parse --short HEAD`.

## 3. What was tested, and what was not

Tested on the PC, this session, from `src/`:

- `psii_touch_test` → `touch map ok`
- `psii_wincfg_test` → `window config ok` (default opacity 65, file value 40, round trip, junk left at 65)
- `psii_padmap_test` → `pad map ok`
- `psii_save_test rom/psii.bin` on a copy of the owner's save → `path checks ok`, `atomic write ok`, `continue loaded the save at frame 1900`, `in-game save ok`
- `psii --help` → exit 0. Desktop `nm` still shows `T main`
- `psii_headless` was relinked after the Android userdir change, then run on a fresh copy of the save: `--press start@1300+5 --press down@1700+3 --press c@1760+5 --fuzz 1 2000 --frames 40000`. `stopped after 40000 frames`, `audio peak 19495`, exit 0, no `FATAL` line. 35.3 s. The copy was removed. The owner's `save.sram` is still 8,192 bytes with the same mtime as before the run
- `python tools/build_disasm.py` → `OK: byte-identical (0711080e968490a6b8c5fafbb9db3e62ba597231)`
- `python tools/validate_decoder.py` → decode, length, mnemonic, and bytes each `19261/19261 ok, 0 failed`
- `packaging/build-apk.sh` produced the APK below. `aapt2 dump badging`, `apksigner verify`, and `unzip -l` were run on that file. `classes.dex` contains `PsiiActivity` and does not contain `psilok` or `PsivActivity`

`libmain.so` in the build tree is aarch64 and exports `SDL_main`, `psii_android_copy_uri`, `psii_android_move_to_back`, and `psii_set_storage_root`. The copies inside the APK are stripped.

The APK was not run. `adb devices` listed no phone and no emulator after the adb daemon started. There is no screenshot and no logcat. Nothing here is evidence that it works on hardware.

Also untested: audio on a device (including crackle), touch feel, a real gamepad, display cutouts, 90/120 Hz pacing, any Android version other than the SDK that compiled it, drag-and-drop on the desktop, and a FUSE AppImage. The Noto fonts are not in the APK. A from-scratch compile of the generated C was not repeated; ninja reused the objects already in `build/android/psii-arm64-v8a`. The packaging script's last run, with those objects current, took 1.7 s.

## 4. APK contents, size, and install steps

`src/dist/psii-recomp-arm64.apk`, 4,158,661 bytes. Signed with APK Signature Scheme v2 and v3 (one signer). v1 and v4 are not used.

`aapt2 dump badging`:

- package `local.psii.recomp`, versionCode `26121923`, versionName `838af63`
- minSdk 24, targetSdk 35, compileSdk 35
- label `PSII Recomp`, debuggable, game
- launchable activity `local.psii.recomp.PsiiActivity`
- native-code `arm64-v8a`
- no `uses-permission` entries

`unzip -l` (17 entries). Native libraries, stored and page-aligned:

- `lib/arm64-v8a/libSDL3.so` — 2,391,200 bytes
- `lib/arm64-v8a/libmain.so` — 1,654,064 bytes

Assets, which are the licence texts and nothing else:

- `assets/LICENSE-GPL-3.0.txt` — this port, GPL-3.0
- `assets/LICENSE-SDL3.txt` — SDL 3.4.22, zlib
- `assets/LICENSE-chips.txt` — Andre Weissflog's chips (`z80.h`), zlib
- `assets/LICENSE-ymfm.txt` — Aaron Giles's ymfm, BSD-3-Clause

Also `classes.dex`, the five launcher PNGs, `resources.arsc`, and the signature block. No ROM, no `.c` or `.h` sources, no `.sram`, no Noto fonts.

Owner steps, from `src/` inside grok-box. `java` is not on the default `PATH`; the script uses `/usr/lib/jvm/java-17-openjdk` when `java` is missing.

```
bash packaging/build-apk.sh third_party/SDL3-3.4.22
adb install -r dist/psii-recomp-arm64.apk
```

Or copy `dist/psii-recomp-arm64.apk` to the phone and install it there. Allow install from that source if Android asks.

1. On the PC, `python tools/prepare_rom.py` writes `rom/psii.bin` (786,432 bytes, SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231`). Copy that file to the phone, for example into Downloads. Do not pick a raw dump. The phone will not convert one.
2. Launch `PSII Recomp`. The first screen is the message, then the system file picker.
3. Pick `psii.bin`. The app copies it into its private files directory and starts. A wrong file is refused and the picker is offered again. If you cancel, tap the screen to open the picker again.
4. The save is `files/psii.sram` next to that copy, and the window config is `files/config.ini`. Back saves and leaves the app in the background.
5. This build is debuggable, and backup is off, so pull the save with:

```
adb exec-out run-as local.psii.recomp cat files/psii.sram > psii.sram
```

A gamepad that is already paired uses the same buttons as the desktop build. The on-screen pad hides while that gamepad is used. `touch_opacity` in `config.ini` is 0 to 100 and defaults to 65.

Keep `~/.psii-keys/psii.jks` and `~/.psii-keys/psii.pass`. A later APK installs over this one only if it is signed with that key.

## 5. Open questions and risks

- Frame pacing on a 90 or 120 Hz panel was not measured. The player asks SDL for vsync 0 and then delays to 59.92 Hz with `SDL_DelayPrecise`. A panel that does not match that wait can stutter, or the delay can drift, and this was not timed on a phone.
- Audio latency and crackle were not heard. On Android the queue cap keeps the newest two frames by dropping older bytes. The desktop path still clears the whole stream. Either one can click if the callback arrives in bursts. There is no device recording to compare.
- `content://` grants are uneven. The copy happens inside the picker callback and refuses a stream that grows past 2 MB or that does not come out as 786,432 bytes. A provider that cannot seek, or that returns a short read, fails that check and the picker is shown again. A right-sized file with a bad header checksum still leaks one 786 KB allocation per try inside `psii_load`.
- SDL's fullscreen path on API 30+ sets the cutout mode to `ALWAYS` after the activity has requested `shortEdges`. The picture uses the safe area in both modes. Whether a notch covers a touch button was not tried.
- The on-screen pad's size, opacity, and the four-second hide after a key are untried on a real touchscreen. A phone with no gamepad should show the controls immediately. That path was not looked at.
- Only `arm64-v8a` is built. minSdk 24 is what the manifest asks for; no older device was installed.
- The next desktop window save rewrites `config.ini` with a `touch_opacity` line. Missing or junk values still mean 65.
