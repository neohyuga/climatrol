# Handoff: PSIIRecomp stage 6 (Grok Build)

## Where things stand

A native Linux port of **Phantasy Star II** (Genesis, USA / Europe Rev A) by static recompilation, built on a fork of PSIVRecomp (MotaviaWorks, GPL-3). **It plays.** The owner has played a battle, healing and a re-save. It boots, plays the title, loads and writes saves, and the music plays. Only the Z80 PCM drums are silent.

Read these first, in order:

1. `handoff.md`: the original plan and rules.
2. `HANDOFF-REPORT.md`: stages 1–2 (the disassembly rebuild, assembler, licences).
3. `HANDOFF-REPORT-stage3.md`: the decoder check, the function map, every indirect jump site, the hook mapping, the save format.
4. `HANDOFF-REPORT-stage5.md`: the runtime, what was tested and what was not.

The repo is `psii-recomp/src` (git, branch `main`, local commits only). The parent folder holds the owner's ROM zips, `roms/`, `save.sram`, and lory90's loose `ps2disasm/` tree. **Never `git init` the parent, and never reference those files from the repo.**

## Build and run

Everything runs in the Arch distrobox **`grok-box`**, which already has git, gcc, make, Wine, Python 3.14, cmake, ninja and SDL3. The host is Bazzite (immutable): **never use `rpm-ostree`**. Install anything missing inside the container with `sudo pacman -S`.

```
cd psii-recomp/src
distrobox enter grok-box -- python tools/prepare_rom.py "../roms/Phantasy Star II (USA, Europe) (Rev A).md"
distrobox enter grok-box -- python tools/build_disasm.py        # rebuilds the ROM byte-identical, writes build/disasm/ps2.lst
distrobox enter grok-box -- python tools/validate_decoder.py    # 19,261/19,261 expected
distrobox enter grok-box -- python tools/resolve.py             # analysis/*.json, .md
distrobox enter grok-box -- python tools/emit.py                # build/gen/psii_*.c
git clone --depth 1 https://github.com/aaronsgiles/ymfm third_party/ymfm   # once; not committed
distrobox enter grok-box -- bash -c 'cmake -S . -B build/cmake -G Ninja && cmake --build build/cmake'
build/cmake/psii rom/psii.bin ../save.sram          # needs a display and audio; copy the save first, the game writes to it
build/cmake/psii_headless rom/psii.bin --frames 1500 --shot build/shots --every 100 --wav build/out.wav
```

`psii_headless` options: `--press BTN@FRAME+LEN` (up down left right a b c start), `--fuzz SEED FROM_FRAME` (random buttons), `--sram FILE`, `--shot DIR --every N` (PPM files), `--wav FILE`. `psii_headless_trace` prints registers at the blocks named in `PSII_TRACE_PC=hexaddr,...` (optionally `PSII_TRACE_FROM=frame`).

To start the game from the title in headless mode with the owner's save: `--press start@1300+5 --press down@1700+3 --press c@1760+5` then a `c` every 150–200 frames. Always run it on a **copy** of `save.sram`.

## Your scope

### 1. Z80 PCM drums (the main task)

The drums are silent. The facts you need:

- The PCM drum program is the Z80 block `PCMDrums` at `$BDC2A` in the ROM. The source puts it under `listing off`, so it is **not in `ps2.lst`**. Its source is `disasm/ps2-retranslation/PSII_Disasm/sound/ps2.pcm_drums.asm`.
- `LoadPCMDrums` (`$5DB8`) copies it into Z80 RAM (`$A00000`–`$A01FFF`). `psii/sound.c` already keeps those bytes, so the data is there; nothing runs it.
- The game's 68000 sound engine (`SoundDriverInput`, `$B9886`, called from VBlank at `$5B06`) triggers drums by writing to Z80 RAM, and takes and releases the Z80 bus with `$A11100` and `$A11200`.
- **Do not edit `tools/emit.py` or the recompiled code for this.** It is a runtime job: `psii/bus.c`, `psii/sound.c`, and new files.
- Suggested design: add floooh's `z80.h` (zlib, from `https://github.com/floooh/chips`, into `third_party/chips/`, gitignored). Run the Z80 for its share of each frame (about 59,736 cycles at 3.58 MHz per frame, 7.67 MHz / 2). Honour the bus request and reset lines as the game does. Mix the DAC (YM2612 register `$2A`, and `$2B` DAC enable) into the audio.
- Reproduce what the 68000 sees: `$A11100` read must report the bus as granted only while the Z80 is stopped. Today the runtime always grants it.
- Check: compare against a reference. The owner has the ROM and can run an emulator; ask for a VGM or WAV of the title theme and the first battle if you want one. A battle is where the drums are most obvious.

### 2. Audio accuracy (after the drums)

- The YM2612 timers are not run: `psii/ym2612.cpp` uses ymfm's default interface, so `set_timer` does nothing. If the engine never reads a timer flag this is fine; check, and say so in the report.
- A frame's audio is made after the frame's register writes, not interleaved with them. A song that depends on mid-frame writes may sound slightly off. Look for tempo and instrument errors by comparing with emulator output.
- `psii/psg.c` is a small SN76489 written from scratch, with levels chosen by ear. Check noise and tone against a reference.
- The DC blocker in `psii/sound.c` is a plain high-pass (0.995). Keep it unless it audibly thins the bass.

### 3. Packaging and polish (only after 1 and 2 are done)

- An AppImage built in `grok-box`, with a small icon, and a window-size and fullscreen setting.
- Gamepad input (SDL3), and a saves folder (`~/.local/share/...`) instead of next to the ROM. Keep reading an emulator's `.sram` (8 KB packed, or 16 KB every-byte).
- Delete the unbuilt PSIV `runtime/` directory, its stale `tools/` (anything PSIV-only: `algol`, `snes`, `fpview` and so on, but check each), and the PSIV half of `README.md`. **Ask the owner first; deleting is hard to undo.**

## Out of scope: do not touch

- `tools/resolve.py`, `tools/emit.py`, `tools/m68k.py`, `analysis/` and `psii/m68k.c`, except for a bug you can prove with a trace. If you find one, report it with the address, the register values and the expected result; fix it only if the fix is small and the owner agrees.
- The retranslation as a build option (stage 7), and cheats. Not yet.
- `psii/vdp.c`'s HV counter (`vdp_read_hv`): battle random numbers may read it and differ from hardware. Note any evidence you find, but do not rework it now.

## Rules (unchanged)

- **No game data in git.** That means no ROM, saves, audio captures, screenshots, or generated C. `git check-ignore` should cover `rom/`, `roms/`, `build/`, `third_party/`, `*.sram`, `*.bin`. Before each commit: `git ls-tree -r -l HEAD | sort -k4 -n | tail -5`. Nothing near 786,432 bytes (the ROM). Note that `.md` is also a ROM extension.
- **Ask before anything public.** No pushes, PRs, issues or releases without the owner's OK. Local commits are fine.
- **Never edit the disassembly's game code.** It is a pinned submodule (`disasm/ps2-retranslation`).
- **Manual fixes go in data files** (`analysis/manual_targets.toml`), each with a comment saying where it came from.
- **Git identity:** commit as `neohyuga <4462186+neohyuga@users.noreply.github.com>`.
- **Licences:** the port is GPL-3 (PSIVRecomp). ymfm is BSD-3, floooh `z80.h` is zlib. The disassembly is non-commercial (see `NOTICE.md` in the submodule). Record any new third-party code and its licence in the report.
- Small local commits, with clear messages.

## Done when

- [ ] The drums play in the title theme and in battle, and the owner confirms by ear.
- [ ] Nothing else regressed: the pipeline above still ends with `OK: byte-identical`, the decoder check passes, and a 40,000-frame `--fuzz` run from the owner's save ends with no fatal report (run it on a copy).
- [ ] The Z80 core and its licence are noted, and the README says how to fetch it.
- [ ] The audio-accuracy findings are written up, even if they are "no difference found".
- [ ] If you reached packaging: an AppImage that runs, and the owner has said yes to any deletions.
- [ ] No game data tracked, nothing pushed.

## When you're done

Write `HANDOFF-REPORT-stage6.md` next to the other reports. Include:

1. What changed, file by file, and why.
2. How the drums work now (bus handshake, timing, mixing) and how you checked them.
3. Audio findings: timers, PSG, mixing, and anything you could not verify.
4. Test results: the pipeline, the decoder check, the fuzz run.
5. Packaging state, and any deletions the owner approved.
6. Open questions and risks.
