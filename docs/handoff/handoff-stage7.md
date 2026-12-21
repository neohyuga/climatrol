# Handoff: PSIIRecomp stage 7 (packaging, for Grok Build)

## Where things stand

A native Linux port of **Phantasy Star II** (Genesis, USA / Europe Rev A) by static recompilation, built on a fork of PSIVRecomp (MotaviaWorks, GPL-3). It plays: boot, title, Continue, field, menus, battle, healing and saving all work (owner-tested). Stage 6 added the Z80 PCM drums (local commit `46c2f43`). **The owner is listening to the drums separately**; if they report a drum problem, that comes first and overrides this handoff.

Read first: `handoff-stage6.md` (build and run commands, rules, layout), `HANDOFF-REPORT-stage5.md`, `HANDOFF-REPORT-stage6.md`. Build commands are the same as in stage 6; `third_party/ymfm` and `third_party/chips` are already fetched and git-ignored.

The repo is `psii-recomp/src` (git, branch `main`, local commits only). **Never `git init` the parent folder, and never reference the loose ROM and `ps2disasm/` files there.**

## Your scope: packaging

Do these in order, one commit each, and test each before the next.

### 1. Saves folder

- Today `psii` saves to `<rom>.sram` (next to the ROM) unless a path is given (`psii/platform_sdl.c`, `psii/run.c`).
- New default: `$XDG_DATA_HOME/psii-recomp/psii.sram`, falling back to `~/.local/share/psii-recomp/`. Create the folder if missing.
- An explicit save path on the command line still wins.
- **Do not lose existing saves.** If the new file does not exist but `<rom>.sram` does, copy it over once and say so on stderr. Never delete the old one.
- Keep reading both formats `bus_sram_import` accepts (8 KB packed, 16 KB every-byte), and keep writing the 8 KB packed format. Do not change the bus or save layout.
- Write safely: write to a temp file in the same folder, then rename, so a crash cannot leave a half-written save.
- Check: run headless/SDL with a copy, save in game, confirm the file lands in the folder and re-loads. Test with `XDG_DATA_HOME` pointed at a temp folder, not the owner's real home.

### 2. Gamepad (SDL3)

- Use SDL3's gamepad API (`SDL_INIT_GAMEPAD`, `SDL_GAMEPAD_BUTTON_*`). Hot-plug works; keyboard keeps working at the same time.
- Mapping: D-pad and left stick = directions (with a dead zone), south = B? Decide by the Genesis layout the keyboard uses today (Z = A, X = B, C = C, Enter = Start) and keep the same positions: **west = A, south = B, east = C, Start = Start**. Write the map in the README.
- In PSII, **C confirms and B cancels**, so check this feels right on a pad.
- Check: no pad is attached on this machine, probably. Test by logic (a headless unit check of the mapping function is fine), and say so plainly in the report. Do not claim you tested a real pad.

### 3. Window settings

- Remember the window size and fullscreen state between runs, in `$XDG_CONFIG_HOME/psii-recomp/config.ini` (or `~/.config/...`). A tiny `key=value` file is enough. Keys: `width`, `height`, `fullscreen`, `integer_scale` (optional).
- Keep the aspect ratio correct (320x224 scaled), with black bars. F11 toggles fullscreen as now.
- Command line flags may override (`--fullscreen`, `--scale N`). Keep `--help` current.
- If the config is missing or has junk, use defaults silently.

### 4. AppImage

- Build it in `grok-box`. Use `linuxdeploy` (or `appimagetool`) fetched into the scratchpad or `third_party/`, **not committed**. Bundle SDL3 if the host will not have it.
- **The AppImage must not contain the ROM.** The game must be given a ROM at runtime. Choose the simplest UX and write it down:
  - first run with no ROM: show a message on stderr and in a small window saying where to put it (`~/.local/share/psii-recomp/psii.bin`) or to pass a path or drag a file onto the window; and
  - accept a ROM path argument as now.
- The ROM the port expects is the byte-identical rebuild of the disassembly (SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231`, 786,432 bytes), not a raw dump. `psii_load` already checks size and header checksum. Explain in the message how to obtain the right file (the repo's `tools/prepare_rom.py` and `tools/build_disasm.py` produce `rom/psii.bin`). Do **not** bundle the generated C or any game data anywhere an end user could redistribute by accident.
- A **desktop file** (`psii-recomp.desktop`) and a simple **icon**. Draw an original icon (e.g. a generated 256×256 PNG with plain shapes and the letters "PSII"); **do not use Sega or Phantasy Star artwork or logos.** Put them in `packaging/`.
- Put the build script in `packaging/build-appimage.sh`, runnable as `distrobox enter grok-box -- bash packaging/build-appimage.sh`. It writes into `dist/` (git-ignored).
- Check: run the built AppImage inside `grok-box` with `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy` for a few seconds with a ROM path and confirm it starts and exits cleanly (as for the SDL binary today, exit 124 on timeout is the pass). Say what you could not check (a real display, audio device, other distros).

## Out of scope: do not touch

- `tools/emit.py`, `tools/resolve.py`, `tools/m68k.py`, `analysis/`, `psii/m68k.c`, the generated code, `psii/vdp.c`, and the sound code (`sound.c`, `psg.c`, `ym2612.cpp`, `z80_impl.c`), unless the owner reports a bug there.
- Deleting `runtime/` and the PSIV-only tools: **ask the owner first** and list exactly what you would remove. If they say yes, do it in its own commit, after the packaging commits. Check each file is unused (CMake, `README.md`, other tools import it) before listing it.
- Retranslation as a build option, cheats, widescreen. Not yet.

## Rules (unchanged)

- **No game data in git:** ROM, saves, audio captures, screenshots, generated C, and now `dist/`, AppImages, icons derived from game art. Before each commit: `git ls-tree -r -l HEAD | sort -k4 -n | tail -5`; `.md` is also a ROM extension.
- **Ask before anything public:** no pushes, PRs, issues, releases or uploads without the owner's OK. A built AppImage stays local.
- **Never use `rpm-ostree`.** Everything runs in `grok-box`; install missing packages there with `sudo pacman -S`.
- **Never edit the disassembly's game code** (`disasm/ps2-retranslation`, a pinned submodule).
- **Git identity:** commit as `neohyuga <4462186+neohyuga@users.noreply.github.com>`. Keep the owner's email out of files and commit text.
- **Licences:** the port is GPL-3. ymfm is BSD-3, floooh chips is zlib, SDL3 is zlib. List anything new you bundle (and its licence) in `README.md` and in the report. The disassembly is non-commercial (see `NOTICE.md` in the submodule): a released AppImage needs the owner's call, so only build it locally.
- Small local commits, clear messages.

## Done when

- [ ] Default save path is under `~/.local/share/psii-recomp/`, existing saves migrate by copy, and writes are atomic. Tested with a temp `XDG_DATA_HOME`.
- [ ] Gamepad mapping exists and is written in the README. The report says whether a real pad was tried.
- [ ] Window size and fullscreen persist in a config file, with flags to override.
- [ ] `packaging/build-appimage.sh` builds an AppImage in `dist/` that starts under dummy drivers, contains no ROM or generated C, and explains what to do when no ROM is found.
- [ ] The stage-6 checks still pass: `python tools/build_disasm.py` says `OK: byte-identical`, `validate_decoder.py` passes 19,261/19,261, and a 40,000-frame `--fuzz` run from a **copy** of the save ends with no fatal report.
- [ ] Nothing game-related tracked, nothing pushed.

## When you're done

Write `HANDOFF-REPORT-stage7.md` next to the other reports:

1. What changed, file by file, and why.
2. How each of the four features behaves, with the paths and flags.
3. What you tested and how, and **what you could not test** (real pad, real display, audio, other distros).
4. The AppImage's contents and size, and confirmation that it holds no game data.
5. The proposed deletion list for `runtime/` and PSIV-only tools, awaiting the owner's answer.
6. Open questions and risks.
