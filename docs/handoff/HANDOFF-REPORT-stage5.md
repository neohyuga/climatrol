# PSII recomp, stage 5 (minimal runtime)

Local commits on `src/` (`main`). Nothing was pushed. Scope, per the owner: a **minimal PSII-only runtime**, PCM drums **silent**.

## Result

- The recompiled game boots, plays the Sega logo and the title, and reaches the New Game / Continue / Erase menu.
- **Continue loads the owner's `save.sram`** and drops into the field (a town map). The party's menus work: item, state, equip, "uses KNIFE", dialogue boxes, status.
- Music plays (YM2612 through ymfm, plus a PSG). Peak level is about 5,000 to 15,000 of 32,767, and the title theme starts about 6 seconds in. **I could not listen to it**: it is checked only by level and pitch over time.
- Soak test: three runs of 40,000 frames (about 11 minutes of play each, 23× real time) from the loaded save with random buttons. No crash, no fatal report.
- The SDL3 front end builds and starts under `SDL_VIDEODRIVER=dummy`. **I have not seen it on a real screen or heard it.** Keys: arrows, Z/X/C = A/B/C, Enter = Start, Esc quits, F11 fullscreen.

## Save format: confirmed against the owner's file

`save.sram` is 8,192 bytes, the odd bytes of `$200001`–`$203FFF` packed together, 8 slots of `$400`:

| Check | Result |
|---|---|
| Checksum | big-endian 16-bit sum of the first `$39E` bytes, stored at `$39E`: correct in all 8 slots |
| Signature | the 96 bytes of `CopyrightString` (`$D75E`) at slot offset `$3A0`: present in all 8 slots |
| Backups | slots 4–7 are byte copies of slots 0–3 |
| Slot summary | at `$380`: 4 bytes of character tiles, 4 of flags, then the level as 2 bytes |

**One correction to the stage-3 report:** the game never writes `$A130F1`. PSII's cartridge has its save RAM mapped all the time (the stage-1 and stage-3 notes copied PSIV's bank-register idea). The bus now maps it permanently; before that fix every slot read as level 0.

## What changed

| File | Change |
|---|---|
| `tools/emit.py` | Hooks reduced to `WaitForVBlank`+4 (`$6B90`, `tst.b (vblank_routine).w`) and `SoundDriverInput`+0 (`$B9886`). Output is `psii_*.c`, `PsiiFunction`, table `psii_functions_us`. No widescreen overrides. |
| `CMakeLists.txt` | Replaced. Builds `psii_code` (generated C + 68000 core), `psii_hw`, `psii_headless`, `psii_headless_trace`, `psii`. No PSIV modules. |
| `psii/m68k.{c,h}`, `diag.{c,h}` | From PSIV's, with the program tables, the RAM-code interpreter (PSII writes no code to RAM) and the JP/RT carts removed. |
| `psii/vdp.{c,h}` | PSIV's VDP as it was (its enhancement hooks stay at their NULL defaults). |
| `psii/bus.{c,h}` | Rewritten: 768 KB ROM, always-mapped 8 KB SRAM, pad, Z80/YM/PSG ports. |
| `psii/sound.c`, `psg.c`, `ym2612.cpp` | YM2612 via ymfm, a small SN76489, a DC blocker, 53,267 Hz output. Z80 bus request is always granted. |
| `psii/frame.c` | The frame: render lines, show, run the VBlank handler, make the frame's audio. No HInt (PSII's is a bare `rte`). |
| `psii/run.c`, `platform_sdl.c`, `platform_headless.c`, `trace.c` | Loading and checking the ROM (size and header checksum), SRAM file, SDL3, headless tooling. |
| `.gitignore`, `README.md` | `*.sram`; the build and run commands. |

`third_party/ymfm` is fetched, not committed (BSD-3). `runtime/` is still in the tree, unbuilt; it is PSIV's and can be deleted once you agree.

## Not done, and what to check next

1. **PCM drums are silent** (as decided). `LoadPCMDrums` (`$5DB8`) copies the Z80 program into Z80 RAM, which the bus keeps; nothing runs it. Later: run it with a Z80 core (floooh `z80.h`) on that RAM and mix its DAC writes.
2. **Not exercised:** battles, the world map and spaceship, shops, the ending, and **writing a save** (the bus handles the writes and marks the file dirty; the game's Save command was not reached). Please try saving in a real session and check the file against an emulator.
3. **Timing is simple:** the YM2612's timers are not run (ymfm's default interface), and the frame's audio is generated after the frame's register writes. If a song's tempo or an effect sounds wrong, that is the first suspect.
4. **VDP:** `vdp_read_hv` is a stub of PSIV's; PSII's battle random numbers may read the beam counter, so battle outcomes can differ from hardware. Nothing was compared against an emulator.
5. **`ErrorTrap`** (every unused vector) restarts the game through `EntryPoint`, as on hardware.
6. **Loose ends from the earlier reports:** the stage-3 report's "Save slot signature source: unverified" is resolved (above).
