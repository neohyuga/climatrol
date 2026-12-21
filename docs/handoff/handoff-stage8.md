# Handoff: PSIIRecomp stage 8 (Android arm64, side-loaded APK, for Grok Build)

## Where things stand

The Linux port of **Phantasy Star II** is done through stage 7: it plays, the drums work, and it has an XDG save folder, an SDL3 gamepad, a persistent window config and a local AppImage. Read first: `handoff-stage6.md` (build commands, rules, layout), `HANDOFF-REPORT-stage7.md` (what exists now), and this file.

The repo is `psii-recomp/src` (git, branch `main`, local commits only). **Never `git init` the parent folder, and never reference the loose ROM and `ps2disasm/` files there.**

The owner's decisions so far:

- **Local only, no release.** The APK is for the owner to side-load on their own phone. It is never uploaded or published. The disassembly is non-commercial.
- **Deletion of `runtime/` and the PSIV tools is deferred** to a later clean-up stage. **Do not delete anything**, and in particular keep `tools/build_android.sh` and `android/`: you will copy from them, not remove them.
- `psii_headless` stays `--sram`-only (see stage 7 report, open question 2). Do not change it.

## Goal

A side-loadable arm64 APK that runs the PSII port on an Android phone: it asks for the ROM once through the system file picker, remembers it, shows the game with touch controls (and a gamepad if one is paired), and saves safely.

## What already exists (from the PSIV fork; not wired to PSII)

- `android/`: `AndroidManifest.xml`, `java/com/psilok/psiv/PsivActivity.java`, `res/` (launcher icons, strings, styles).
- `tools/build_android.sh SDL3_SOURCE_DIR [OUT_DIR]`: a Gradle-free pipeline (NDK CMake for SDL3 and `libmain.so`, javac and d8 for the Java glue, aapt2, zipalign, apksigner). It targets the PSIV CMake target `psiv`, package `com.psilok.psiv`, minSdk 24, targetSdk 35, ABI `arm64-v8a`.
- `runtime/touch.c`: the PSIV on-screen pad, for reference only. It depends on the PSIV runtime; do not link `runtime/`.

None of this builds PSII yet. This machine has **no Android SDK or NDK**.

## Rules specific to this stage

- Do not edit `tools/emit.py`, `tools/resolve.py`, `tools/m68k.py`, `analysis/`, `psii/m68k.c`, `psii/vdp.c`, the sound code, or the generated code. The desktop `psii` and `psii_headless` must keep building and behaving as before (the stage 7 tests are the check).
- **Do not copy or rename into `src/` anything from the PSIV half that carries PSIV branding** (`com.psilok.*`, "PSIV", the PSIV icons). Make a new package id (not `com.psilok.*`), new strings, and a new original icon (reuse the idea of `packaging/psii-recomp.png`; no Sega or Phantasy Star art).
- **Signing key:** make a new debug-grade keystore **outside the repo** (for example `~/.psii-keys/`, never committed, password file beside it). Tell the owner to keep it: Android installs an update only over the same key.
- Put new files in `android/` (reuse the folder, rewritten for PSII) and `tools/build_android_psii.sh` or `packaging/build-apk.sh`. Prefer `packaging/` for the new script and leave `tools/build_android.sh` untouched.
- `dist/`, `build/android/`, `*.apk`, `*.jks`, `*.pass` must be git-ignored. Check with `git check-ignore`.
- **No game data in git** (ROM, saves, generated C, screenshots). The APK must not contain the ROM or the generated C sources (compiled code in `libmain.so` is fine; it is the same as the AppImage). Before each commit: `git ls-tree -r -l HEAD | sort -k4 -n | tail -5`.
- Everything runs in `grok-box`; install packages there with `sudo pacman -S`. Never `rpm-ostree`. Download the SDK, NDK and SDL3 source into the scratchpad or `third_party/` (git-ignored), not into git.
- Commit as `neohyuga <4462186+neohyuga@users.noreply.github.com>`. Keep the owner's email out of files and commit text. No pushes.
- Licences: SDL3 is zlib, floooh chips zlib, ymfm BSD-3. List anything new that the APK bundles (and its licence) in the README and the report.

## Your scope, in order (one commit each, tested before the next)

### 1. Toolchain and a first native build

- Install in `grok-box` (or into a user directory): JDK 17+, Android command-line tools, platform `android-35` (or the platform the script names), build-tools, and an NDK (r27 or newer). Fetch the SDL3 source release matching the SDL3 the desktop build uses (`pkg-config`/`SDL_GetVersion`).
- Make the CMake build produce `libmain.so` for Android: when `ANDROID` is set, build `psii` as a **SHARED library named `main`** (SDL3's activity loads `libmain.so` and calls `SDL_main`). Use `SDL_main.h` and keep desktop `main()` working. Keep this behind `if(ANDROID)` so the Linux targets do not change.
- Check: `libmain.so` links for `arm64-v8a` with no `-Werror` regressions, and `file`/`llvm-readelf` shows aarch64. The generated code is 94k lines; note the build time.

### 2. Platform layer for Android (in `psii/`, with small `#ifdef __ANDROID__` areas or a new `psii/platform_android.c`)

- **Paths:** `psii/userdir.c` uses `$XDG_*` and `$HOME`. On Android use `SDL_GetAndroidInternalStoragePath()` (or `SDL_GetPrefPath`) for `psii.sram`, `psii.bin` and `config.ini`. Keep the atomic writer and the one-time-copy logic. Keep the Linux behaviour byte-for-byte.
- **ROM:** no argv. If `<files>/psii.bin` is missing or fails `psii_load`, show a short on-screen message (the screen can be a plain SDL surface with text drawn from a tiny built-in font, or an Android `AlertDialog` through JNI) and open the system picker with `SDL_ShowOpenFileDialog` (SDL3 supports it on Android). Copy the chosen file into `<files>/psii.bin` using SDL's IO (`SDL_IOFromFile` handles `content://` URIs). Then run `psii_load`. The message must say the ROM has to be the byte-identical rebuild (SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231`, 786,432 bytes), as in stage 7, and a wrong file shows the message again.
  - Also let the picker accept a raw `.md`/`.bin`; but do **not** try to convert a raw dump on the phone. The owner will produce `rom/psii.bin` on the PC (`tools/prepare_rom.py`) and copy it to the phone.
- **Lifecycle:** save SRAM on `SDL_EVENT_WILL_ENTER_BACKGROUND` / `SDL_EVENT_TERMINATING`. Pause emulation and audio while backgrounded; resume cleanly. Rotating or resizing must not crash (use landscape, see the manifest).
- **Audio:** SDL3 audio stream at `SOUND_RATE` stereo S16 works on Android; check the queue-cap logic in `platform_audio` still behaves when the callback pace is bursty. Report any crackle.
- **Display:** keep 320×224 letterboxed. Use `SDL_LOGICAL_PRESENTATION_INTEGER_SCALE` as an option. Allow immersive fullscreen (hide the system bars) and respect display cutouts (draw the game inside the safe area, controls may use the rest).

### 3. Touch controls

- New `psii/touch.c` and `psii/touch.h`: an on-screen **D-pad (left), A/B/C (right), Start**, drawn with plain SDL shapes (no art needed), multi-touch, finger-slide between buttons, and a configurable opacity. Map to the same `PAD_*` bits as the keyboard and gamepad; OR the three sources.
- Controls appear only when a touchscreen is the active input; hide them when a gamepad is used or a physical keyboard key was pressed in the last seconds (`SDL_GetTouchDevices`, `SDL_EVENT_FINGER_*`; use SDL's finger events with the logical coordinates, not the mouse emulation).
- Layout: in landscape, controls sit in the black bars when the screen is wider than 320:224, and over the picture (semi-transparent) otherwise. Put a small ✕/menu button for quit-to-picker is **not** needed: Android Back = go to the background (save first).
- Keep a pure function for hit-testing (like `padmap.c`) and a headless test `psii_touch_test` of the mapping, as stage 7 did for the gamepad. A real phone check is the owner's.
- Haptics: none required.

### 4. Package the APK

- Adapt `tools/build_android.sh` into `packaging/build-apk.sh` (a copy, do not edit the original): new package id, activity class (`PsiiActivity`, extending `org.libsdl.app.SDLActivity`, `getLibraries()` returns `{"SDL3","main"}`), manifest, strings, original launcher icon (adaptive or the old `mipmap-*` set, generated by a small script from `packaging/psii-recomp.png`), `ABIS=arm64-v8a`, minSdk 24, `android:screenOrientation="sensorLandscape"`, no permissions except `VIBRATE` if you keep rumble (drop it otherwise).
- `android:extractNativeLibs`, `allowBackup="false"` (the save is the ROM-adjacent data; the owner can copy it by adb), and no `INTERNET` permission.
- Output `dist/psii-recomp-arm64.apk`, **not committed**.
- Run `aapt2 dump badging`, `apksigner verify`, and `unzip -l`: confirm no ROM, no `.c`, no `.sram` inside, and list the native libs. State the APK size.

### 5. Test what you can, say what you cannot

- On the PC: `psii_headless`, `psii_save_test`, `psii_padmap_test`, `psii_wincfg_test`, the touch mapping test, and the stage 6 checks (`build_disasm.py` byte-identical, `validate_decoder.py` 19,261/19,261, a 40,000-frame `--fuzz` run from a **copy** of the save with no `FATAL`).
- If an Android emulator or the owner's phone is reachable by `adb`, install and run it, take a screenshot with `adb exec-out screencap`, read `adb logcat -s SDL SDL_main` and say what you saw. If no device is available, **say plainly the APK was not run**. Do not claim it works on hardware.
- Write the exact steps for the owner: build command, `adb install -r dist/psii-recomp-arm64.apk` (or copy to the phone and install, allow "install unknown apps"), put `rom/psii.bin` on the phone (Downloads), launch, pick the file, expected first-run behaviour, where the save lives and how to pull it with `adb` (`adb exec-out run-as <package> cat files/psii.sram` works only for a debuggable build: say which you chose, and prefer making the build debuggable for this local test so that `run-as` works).

## Out of scope

- 32-bit ARM and x86 Android ABIs; Play Store, app bundles, any upload.
- Cloud saves, cheats, widescreen, retranslation, shaders.
- Deleting `runtime/` or the PSIV tools; `psii_headless` changes.
- A raw ROM converter on the phone.

## Done when

- [ ] `libmain.so` for arm64 builds from CMake with `ANDROID`; the Linux targets build and pass their stage 7 tests unchanged.
- [ ] Paths, ROM picker, lifecycle saves and touch controls exist, with a headless test for the touch map.
- [ ] `packaging/build-apk.sh` produces a signed `dist/psii-recomp-arm64.apk` that contains no ROM or generated C; the key is outside the repo.
- [ ] The report says whether the APK was run on a device or emulator, and what you saw.
- [ ] The stage 6 checks still pass. Nothing game-related tracked, nothing pushed, nothing deleted.

## When you're done

Write `HANDOFF-REPORT-stage8.md` next to the other reports:

1. What changed, file by file, and why (commit table).
2. How the Android build behaves: package id, paths, first-run flow, touch layout, lifecycle.
3. Exactly what was tested and what was not (device, audio, touch feel, performance, other Android versions).
4. The APK contents and size; the install steps for the owner.
5. Open questions and risks (for example: frame pacing on 90/120 Hz screens, audio latency, scoped-storage quirks with `content://` URIs).
