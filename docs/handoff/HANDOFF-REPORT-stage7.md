# PSII recomp, stage 7 (packaging)

Local commits on `src/` (`main`), author `neohyuga <4462186+neohyuga@users.noreply.github.com>`. Nothing was pushed. The branch is 10 commits ahead of `origin/main`. Scope taken from `handoff-stage7.md`: saves, gamepad, window settings, then a local AppImage. Nothing in `runtime/` or the PSIV tools was deleted. Sound code was not touched. No drum bug was reported.

| Commit | Subject |
|---|---|
| `816d148` | Stage 7: keep the battery save under the XDG data directory. |
| `9f2630f` | Stage 7: read an SDL3 gamepad alongside the keyboard. |
| `ce940dc` | Stage 7: remember the window size and fullscreen state. |
| `ddfb97d` | Stage 7: build a local AppImage that does not contain the ROM. |

The working tree is clean. The report itself sits next to the other reports, outside the git repo.

## What changed

### `816d148` saves

| File | Change |
|---|---|
| `psii/userdir.h`, `psii/userdir.c` | New. XDG data directory, `mkdir -p`, atomic write, save-path choice, one-time copy. |
| `psii/run.c` | `psii_save_sram` writes the 8 KB packed image through `psii_write_atomic` and clears the dirty flag only after that succeeds. |
| `psii/platform_sdl.c` | The SDL player resolves the default path. `--help` names it. |
| `psii/save_test.c` | New. Path checks, atomic write, and one in-game save. Linked as `psii_save_test`. |
| `CMakeLists.txt` | `userdir.c` is part of `psii_hw`, so both front ends share the writer. Adds `psii_save_test`. |
| `README.md` | The save paragraph under "Building and running the port". |

`psii/bus.c` did not change. Import still accepts 8 KB packed and 16 KB odd-bytes. Export is still 8 KB packed.

### `9f2630f` gamepad

| File | Change |
|---|---|
| `psii/padmap.h`, `psii/padmap.c` | New. `psii_map_pad` turns buttons and the left stick into the Genesis pad bits. |
| `psii/padmap_test.c` | New. Headless checks of that function. Linked as `psii_padmap_test`. |
| `psii/platform_sdl.c` | `SDL_INIT_GAMEPAD`, hot-plug, keyboard OR gamepad. |
| `CMakeLists.txt` | Builds `padmap.c` into `psii` and adds the test. |
| `README.md` | The key and pad paragraph. |

### `ce940dc` window

| File | Change |
|---|---|
| `psii/wincfg.h`, `psii/wincfg.c` | New. Load, save, and apply `config.ini`. |
| `psii/wincfg_test.c` | New. Linked as `psii_wincfg_test`. |
| `psii/userdir.h`, `psii/userdir.c` | `psii_config_dir`: `$XDG_CONFIG_HOME/psii-recomp`, or `~/.config/psii-recomp`. |
| `psii/platform_sdl.c` | Loads the file, honours `--fullscreen`, `--windowed` and `--scale`, letterboxes 320×224, writes the file on a clean quit. |
| `CMakeLists.txt` | Builds `wincfg.c` into `psii` and adds the test. |
| `README.md` | The window paragraph, including `--help`. |

### `ddfb97d` AppImage

| File | Change |
|---|---|
| `packaging/build-appimage.sh` | New, mode `100755`. Builds `psii` and writes `dist/psii-recomp-x86_64.AppImage`. |
| `packaging/psii-recomp.desktop` | New. `Exec=psii %f`. The comment says the package does not include a ROM. |
| `packaging/psii-recomp.png` | New. 256×256, 1,219 bytes. Original mark: navy field, a gold ring, a blue disc, cream pixel letters "PSII". No Sega or Phantasy Star art. |
| `psii/platform_sdl.c` | No ROM argument: use `psii.bin` in the data directory if it is there, otherwise print the message and wait for a drop. |
| `README.md` | The no-ROM paragraph and an AppImage section. The PSIV half of the README, from `# PSIV Recomp` down, was left as it was. |

`dist/` and `third_party/` were already gitignored. `git check-ignore` covers the AppImage and `third_party/linuxdeploy/linuxdeploy-x86_64.AppImage`. The largest blobs already in `HEAD` are the Noto fonts and the PSIV launcher assets (`runtime/launcher_logo.h` is 1,071,632 bytes). The new icon is 1,219 bytes. Nothing near the 786,432-byte ROM was added.

## How the four features behave

### Saves

The SDL player (`psii`) writes `$XDG_DATA_HOME/psii-recomp/psii.sram`, or `~/.local/share/psii-recomp/psii.sram` when `XDG_DATA_HOME` is unset. It creates the directory. A second command-line argument is the save path and is used as given; that path is not created just by naming it.

If the default file is missing and `<rom>.sram` exists and is 8,192 or 16,384 bytes, those bytes are copied once. Stderr says `copied <src> to <dst>`. The original is left in place. A later run does not copy again. Any other size is left where it is, with a line on stderr. The copy uses the same atomic writer. A 16 KB source stays 16 KB until the game next saves, which always writes the 8 KB packed image.

If neither `XDG_DATA_HOME` nor `HOME` is set, or the directory cannot be created, stderr says so and the path falls back to `<rom>.sram`.

Writes go to `mkstemp` in the same directory (`path.XXXXXX`), then `fflush`, `fsync`, `fclose`, `rename`, then `fsync` on the directory. A failed write leaves `bus_sram_dirty` set and prints `could not write <path>`. The SDL player tries this about every two seconds, and again on a clean quit (Esc or the window close). Startup prints `save: <path>`.

`psii_headless` does not use the XDG default. It writes only when `--sram FILE` was passed and the save is dirty, and it writes that file. A fuzz or a screenshot run with no `--sram` does not touch a save. This was a choice so those runs cannot reach the real file. See the open questions.

### Gamepad

SDL is initialised with `SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD`. The first pad `SDL_GetGamepads` returns is opened. `SDL_EVENT_GAMEPAD_ADDED` opens a pad if none is open. `SDL_EVENT_GAMEPAD_REMOVED` closes that pad and scans again. The keyboard is read on every frame and OR-ed with the pad.

| Control | Genesis bit | Same as |
|---|---|---|
| D-pad, and left stick past the dead zone | directions | arrows |
| West | A | Z |
| South | B | X |
| East | C | C |
| Start | Start | Enter |

The dead zone is 8,000 counts, the figure SDL gives for a stick at rest. The tests use a strict comparison, so ±8,000 is still center and ±8,001 counts. Stick Y is negative for up. C confirms and B cancels, as on the keyboard. Esc still quits. F11 still toggles fullscreen.

### Window

`$XDG_CONFIG_HOME/psii-recomp/config.ini`, or `~/.config/psii-recomp/config.ini`. Four lines: `width`, `height`, `fullscreen`, `integer_scale`. A missing file, a blank line, a `#` comment, a line with no `=`, a non-integer, an unknown key, or a value outside range leaves that field at its default and prints nothing.

Defaults are 960×672, windowed, `integer_scale` 0. Accepted ranges: width 320–7680, height 224–4320, and `fullscreen` and `integer_scale` only 0 or 1.

`--fullscreen` and `--windowed` override the file for that run. The last of those two wins. `--scale N` (1 to 8) sets the window to `320*N` by `224*N` for that run. `--scale` outside 1–8, or with no number, prints the usage and exits 2. `--help` prints the usage on stdout and exits 0. An unknown `--` option exits 2.

The picture is the game's frame, kept at its pixel size, with `SDL_LOGICAL_PRESENTATION_LETTERBOX` or, when `integer_scale` is 1, `SDL_LOGICAL_PRESENTATION_INTEGER_SCALE`. Startup prints `window: WxH` and adds ` fullscreen` when that flag is set. A resize while fullscreen is ignored, so the saved size stays the windowed size. The file is written from the clean-quit path. A `SIGTERM` (the `timeout` used in the checks) does not run that path, so a killed process does not update the file.

### No ROM, and the AppImage

`packaging/build-appimage.sh` is meant to be run as:

```
distrobox enter grok-box -- bash packaging/build-appimage.sh
```

This session was already inside grok-box (`distrobox` is not on `PATH` here), so the build was the script itself. It refuses to start unless `build/gen/psii_00.c` exists, configures and builds `psii`, and downloads linuxdeploy into `third_party/linuxdeploy/` if that file is missing. The download is the continuous x86_64 AppImage from GitHub releases, 19,851,768 bytes, not committed. The script sets `APPIMAGE_EXTRACT_AND_RUN=1` and `ARCH=x86_64`, then runs linuxdeploy with the `psii` binary, the desktop file and the icon, `--output appimage`. The result is renamed to `dist/psii-recomp-x86_64.AppImage` when linuxdeploy picks another name. The committed script does not export `VERSION`. The image on disk was produced one edit earlier, while the script still set `VERSION=local` and then renamed `psii-recomp-local-x86_64.AppImage`. The player inside that image is the one this commit built. The script was not run again after the `VERSION` line was removed.

With no positional ROM, `psii` uses `$XDG_DATA_HOME/psii-recomp/psii.bin` (or the `~/.local/share/...` path) when that file exists. Otherwise it prints the message on stderr and opens a 760×340 window titled `psii-recomp`. That window is not fullscreen, even if the config says fullscreen. Esc or closing it exits 2. A file dropped on it is copied into the path buffer and loaded. A command-line path that fails `psii_load` still exits 1 and does not open the picker. A default or dropped file that fails the check prints the message again and waits.

The message names the path, a command-line example, and the drop. It asks for the byte-identical rebuild, SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231`, 786,432 bytes. `tools/prepare_rom.py` checks a dump and writes `rom/psii.bin`. `tools/build_disasm.py` rebuilds that image and checks it is byte-identical; it does not itself write `rom/psii.bin`. `psii_load` still checks the size and the header checksum (big-endian word sum from `0x200` is `0x3792`).

`tools/prepare_rom.py` and `tools/build_disasm.py` are how a checkout produces the image. The AppImage does not carry either tool.

## What was tested

All of this used a temporary `XDG_DATA_HOME` and `XDG_CONFIG_HOME`, or `/tmp` directories the tests create. The owner's home directory was not the target. The owner's `save.sram` was only copied.

Save (`psii_save_test rom/psii.bin` on a copy), this session: `path checks ok`, `atomic write ok`, `continue loaded the save at frame 1900`, `in-game save ok`. That covers the one-time copy, a second resolve that does not copy again, an explicit path that is not created, a 16 KB copy, the fallback when `HOME` is unset, an even address that does not dirty SRAM, odd bytes `0x11`/`0x22`/`0x33` written and replaced (not appended), a 16 KB odd-byte import, and a short file rejected. The in-game part continues with the stage-6 presses (`start` at 1300, `down` at 1700, `c` at 1760). At frame 1900, once the first 32 bytes of `$FFFFC000` match SRAM, it flips RAM byte `0x10`, calls the game's `SaveData` at `$D610` with `D5 = 0`, and checks the file, the slot checksum, a reload, and that the legacy file is unchanged. It does not walk a character to a save NPC.

Gamepad (`psii_padmap_test`), this session: `pad map ok`. The test covers a null pad, rest, the dead-zone boundary, the corners, D-pad plus west, every bit, and up together with a stick pushed down. SDL with `SDL_INIT_GAMEPAD` and no pad was run in the earlier session (dummy video and audio, `timeout`, exit 124).

Window (`psii_wincfg_test`), this session: `window config ok`. It uses a temporary `XDG_CONFIG_HOME` and checks the default, junk, a spaced `width`/`height`/`fullscreen`/`integer_scale` file, `--windowed` with `--scale 4` (1280×896, fullscreen cleared, integer scale kept), a scale outside 1–8 left alone, a save/load round trip, and `fullscreen=1` alone keeping 960×672. Earlier in the session, the SDL binary printed `window: 640x448 fullscreen` from a config file and left that file unchanged after `SIGTERM`; `--windowed --scale 4` printed `window: 1280x896`; a junk file printed `window: 960x672` with no error; `--help` exited 0; `--scale 9` and `--scale` with no number exited 2.

AppImage, this session, `APPIMAGE_EXTRACT_AND_RUN=1`, `SDL_VIDEODRIVER=dummy`, `SDL_AUDIODRIVER=dummy`:

- With `rom/psii.bin`: exit 124, `window: 960x672`, `save:` under the temporary data directory.
- With no ROM: exit 124, the full "No ROM found." message, pointing at `<temp>/psii-recomp/psii.bin`, including the SHA-1, the size, and both tool names.

Stage 6, this session, after the four commits, from `src/`:

- `python tools/build_disasm.py` → `OK: byte-identical (0711080e968490a6b8c5fafbb9db3e62ba597231)`
- `python tools/validate_decoder.py` → decode, length, mnemonic and bytes each `19261/19261 ok, 0 failed`. The assembler is wine `disasm/ps2-retranslation/PSII_Disasm/AS/win32/asw.exe`. That tree was not edited. `git status` stayed clean.
- Fuzz on a copy of `../save.sram`, the stage-6 presses, `--fuzz 1 2000 --frames 40000`: `stopped after 40000 frames`, `audio peak 19495`. No `FATAL` line. The copy was removed.

`tools/emit.py`, `tools/resolve.py`, `psii/m68k.c`, `psii/vdp.c` and the sound sources were not modified.

### What was not tested

- A real gamepad. None was attached. The mapping was checked as a function, and the SDL init was checked with no pad.
- A real display. Integer-scale black bars were not looked at. Drag-and-drop was not tried: the dummy driver does not deliver a drop.
- A real audio device. Dummy audio only.
- FUSE. The AppImage was run with `APPIMAGE_EXTRACT_AND_RUN=1`.
- Any distro other than grok-box.
- A clean quit writing `config.ini` from the AppImage. The smoke tests are killed by `timeout`, and that path does not save the window file.
- Whether the icon is the one you want to keep.

## The AppImage

`src/dist/psii-recomp-x86_64.AppImage` is 2,800,120 bytes, mode `rwxr-xr-x`. It is gitignored. linuxdeploy also left `dist/AppDir/`, gitignored with it:

| Path | What it is |
|---|---|
| `AppRun` | Symlink to `usr/bin/psii`. |
| `psii-recomp.desktop`, `.DirIcon`, `psii-recomp.png` | The desktop entry and the icon. |
| `usr/bin/psii` | 1,497,441 bytes, stripped. `RUNPATH` `$ORIGIN/../lib`. Needs `libSDL3.so.0`, and also `libstdc++.so.6`, `libm.so.6`, `libgcc_s.so.1`, `libc.so.6`. |
| `usr/lib/libSDL3.so.0` | 3,363,777 bytes. Soname `libSDL3.so.0`. `RUNPATH` `$ORIGIN`. Needs libm and libc. |
| `usr/share/applications/psii-recomp.desktop` | Same desktop file. |
| `usr/share/icons/hicolor/256x256/apps/psii-recomp.png` | The 1,219-byte icon. The other hicolor sizes are empty directories. |

A 128-byte slice of `rom/psii.bin` at `0x200` is absent from `usr/bin/psii` and from `libSDL3.so.0`. The AppDir has no `.c` file, no `.sram`, and no cartridge image. The help text's SHA-1 is in the executable, because the no-ROM message prints it. `appstreamcli` was missing at build time, and linuxdeploy warned about AppStream metadata. Those warnings did not stop the build.

linuxdeploy skipped deploying libstdc++, libm, libgcc_s and libc, so the AppImage still needs a host new enough for this build. SDL3 can open Wayland, X11 and audio drivers that are not in the image. Only the dummy drivers were used.

## Licences

No new licence was committed. The port stays GPL-3. ymfm stays BSD-3. floooh chips stays zlib. SDL3, which the AppImage now bundles, is zlib.

Fetched at build time and not committed: linuxdeploy (MIT) and the appimagetool it uses for `--output appimage` (MIT), plus the AppImage type-2 runtime (MIT). Those names are the upstream licences. They are not files in the git tree. The README AppImage section names linuxdeploy (MIT) and the bundled SDL3 (zlib).

The disassembly is non-commercial (`NOTICE.md` in the submodule). The AppImage stayed on this machine.

## Proposed deletion, waiting for an answer

Nothing was deleted. `psii/` does not include `runtime/`. `CMakeLists.txt` does not build it. The only `tools/` name in that CMake file is `tools/emit.py`, in a comment and an error string.

These are unused by the PSII build. Say if they should go, in one commit after this packaging work. That commit should also trim the references the PSIV half of `README.md` and `docs/PLAN.md`, `docs/IDEAS.md` and `docs/TESTERS.md` still make to these paths. Those docs, `android/`, and `res/` are not on the list.

Keep these. The pipeline imports them, or CMake names them:

`tools/prepare_rom.py`, `tools/build_disasm.py`, `tools/validate_decoder.py`, `tools/resolve.py`, `tools/emit.py`, `tools/game.py`, `tools/listing.py`, `tools/m68k.py`, `tools/program.py`, `tools/version.py`.

`analysis/` was out of scope and is not proposed.

Remove, if you agree:

- The whole `runtime/` directory (139 files).
- These loose files: `tools/algol_sections.py`, `tools/arena_spec.py`, `tools/battle_probe.py`, `tools/battle_test.py`, `tools/build_android.sh`, `tools/charplates.py`, `tools/fontface.py`, `tools/journal_check.py`, `tools/jp_charset.py`, `tools/jp_charset.txt`, `tools/make_discord_mark.py`, `tools/make_icon.py`, `tools/make_journal.py`, `tools/make_launcher_logo.py`, `tools/make_title_art.py`, `tools/package.py`, `tools/package_editors.py`, `tools/romaddr.py`, `tools/sfx_census.py`, `tools/sfx_study.py`, `tools/soundcheck.py`, `tools/spritemod_proof.py`, `tools/vgmcompare.py`, `tools/vgmstate.py`, `tools/wave_spec.py`.
- These directories, including the non-Python files inside them:
  - `tools/bizhawk/` (10): `bot.lua`, `check.py`, `diffdump.py`, `jukebox.lua`, `movie.lua`, `newgame.lua`, `probe.lua`, `record.lua`, `record_play.lua`, `sprites.py`.
  - `tools/movies/` (9): `academy.movie`, `battle1.movie`, `opening.movie`, `pixel.py`, `save_academy.movie`, `saves.py`, `session1.movie`, `trace2movie.py`, `try.py`.
  - `tools/music/` (8): `app/build.bat`, `app/make_icon.py`, `app/music.ico`, `app/Workshop.cs`, `check.js`, `index.html`, `make_thumb.py`, `README.md`.
  - `tools/sfxlib/` (8): `audition.py`, `briefs.py`, `build.py`, `candidates.py`, `fetch.py`, `inventory.py`, `originals.json`, `sources.json`.
  - `tools/snes/` (2): `aram_dump.lua`, `sound_ram.py`.
  - `tools/sprites/` (12): `app/build.bat`, `app/WebView2-license.txt`, `app/Workshop.cs`, `app/workshop.ico`, `attack_film.py`, `attack_table.py`, `attacks.json`, `film.json`, `index.html`, `README.md`, `stance_table.py`, `stances.json`.
  - `tools/translate/` (9): `app/build.bat`, `app/translate.ico`, `app/Translator.cs`, `index.html`, `ips_data.py`, `port-words-ja.txt`, `port_words.py`, `psiv_translate.py`, `README.md`.
  - `tools/voice/` (7): `app/Booth.cs`, `app/booth.ico`, `app/build.bat`, `app/make_icon.py`, `check.js`, `index.html`, `README.md`.

## Open questions and risks

1. Should `runtime/` and the tools listed above be deleted, and should that commit also trim the PSIV README and `docs/` references? `android/` and `res/` were left off the list on purpose.
2. Should `psii_headless` stay `--sram`-only? It does today, so a fuzz run cannot write the XDG save. The SDL player is the one that defaults to `~/.local/share/psii-recomp/psii.sram`.
3. Is `packaging/psii-recomp.png` acceptable? It is an original 256×256 mark. It has not been seen on a real desktop.
4. The AppImage is local only. Publishing one needs your call because the disassembly is non-commercial.
5. The image still needs the host's glibc, libstdc++, libm and libgcc_s. A machine with an older glibc will not start it. Video and audio backends that SDL3 opens with `dlopen` are not bundled. grok-box with the dummy drivers is the only launch that was tried.
6. `config.ini` is written on a clean quit. A kill, including the `timeout` used here, leaves the previous file in place.
7. The in-game save check calls `SaveData` after Continue has loaded the slot. It does not use a save point in the field.
8. CMake prints `Could NOT find PkgConfig`. `find_package(SDL3 CONFIG)` still finds `/usr/lib/cmake/SDL3`. The build succeeds. That warning is not a failure.
9. Nothing was pushed. `main` is 10 commits ahead of `origin/main`.
