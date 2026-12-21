# PSII recomp, stage 6 (Z80 PCM drums)

Local commit on `src/` (`main`): `46c2f43`. Nothing was pushed. Scope taken from `handoff-stage6.md`: the drums. Audio accuracy is written up from what this run could check. Packaging was not started, and nothing was deleted.

## Result

The Z80 drum program runs. On the title theme it plays one centered hit every 115 frames (about 1.9 s), starting with the music at frame 364. After Continue on the owner's save the driver also sends the other drum commands, including the left and right toms, and those hits lean to the correct speaker. A 40,000-frame fuzz from that save finished with no fatal report.

I have not heard it. The checks below are levels, timing, and the bytes the Z80 wrote. Please listen to the title and to a battle before treating the drums as done.

## What changed

| File | Change |
|---|---|
| `psii/z80_impl.c` | New. Compiles floooh's `z80.h` (`CHIPS_IMPL`) in one file. |
| `psii/sound.c` | Runs that Z80 on the RAM `LoadPCMDrums` already fills. Bus request and reset behave as the 68000 expects. Each audio sample is generated between Z80 cycles, so YM2612 register `$2A` is in the mix. |
| `psii/sound.h` | Comment only. The calls are unchanged. |
| `CMakeLists.txt` | Builds `z80_impl.c`. Fails the configure if `third_party/chips` was not fetched. The chips header is compiled with warnings off. |
| `README.md` | How to clone `z80.h`, and that the drums play. |

`psii/bus.c` did not change. It already sends `$A11100`, `$A11200`, `$A00000` and `$A04000` to `sound.c`.

`third_party/chips` is floooh/chips commit `7ef8776f637a6424ac615da64de6b968b06de791`, zlib licence (`chips/LICENSE`, copyright Andre Weissflog). Fetched, not committed, same as ymfm. The port stays GPL-3.

## How the drums work

`LoadPCMDrums` (`$5DB8`) is unchanged. It requests the bus, copies `PCMDrums` into `$A00000`, pulses reset, and lets go. The program starts at address 0 with interrupts disabled, points the DAC on (`$2B` = `$80`), and polls `$1FFF`.

A drum is a byte the 68000 stores at `$A01FFF` while it holds the bus. Bit 7 means "play". The low bits pick the sample and the `djnz` delay. The ones this run actually sent:

| Command | What the Z80 plays | Pan the 68000 sets first |
|---|---|---|
| `$C0` | 513 bytes at `$189B`, delay 4 | both |
| `$88` | 385 bytes at `$118`, delay 5 | both |
| `$84` | 2048 bytes at `$299`, delay 7 | both |
| `$80` | the tom at `$A99`, delay 2 | left |
| `$81` | the same tom, delay 4 | both |
| `$82` | the same tom, delay 8 | right |

Each sample byte is shifted right one bit and written to register `$2A`. Bit 7 of `$1FFD` is set across that write. `StopZ80` gives the bus back and retries while the bit is set, so a release runs the Z80 for 32 cycles: long enough to finish the write (~89 cycles of "busy"), shorter than the gap before the next one (~177 cycles on the fastest drum). A longer slice can land inside the next write and the retry never ends.

`$A11100` bit 0 reads as 0 only while the Z80 is stopped (reset held, or the bus requested). It used to read as granted all the time. The grant is immediate, between Z80 ticks. Hardware takes a few cycles; the game's `btst` loop accepts the immediate answer.

Clock: the Z80 runs at 3,579,545 Hz, about 59,737 cycles a frame (59.922751 Hz). One YM2612 sample is 67.2 of those cycles, and the sample is generated then, PSG included, then the existing 0.995 high-pass. The 68000's own FM and PSG writes still happen in a burst at VBlank; the DAC writes do not.

The Z80 bank window at `$8000` is not connected. This program never reads it.

## How it was checked

Headless, no sound device. Counts were taken with a temporary log that is not in the commit.

Title, 1,800 frames, no save:

- Z80 RAM byte 0 is `$F3` (`di`) once `LoadPCMDrums` has run, and the PC sits in the poll at `$68`.
- Commands are `$C0` at frames 364, 479, 594, and every 115 frames after that.
- DAC writes equal 513 times the number of hits. That is the whole sample, not a truncated one.
- In the waveform the sample-to-sample difference is about 180 through the 40 ms of a hit and about 50 to 70 between hits, and it falls off across the hit. Peak level 6,490. Music is silent until 6.0 s, which is the same frame the first drum is sent.

Continue on a copy of `save.sram` (`start` at 1300, `down` at 1700, `c` at 1760), 4,000 frames:

- From frame 1322 the commands are `$C0`, `$88`, `$84`, `$80`, `$81` and `$82`. `$90` and `$A0` were not sent in this stretch; they use the same playback loop.
- A 60 ms window on `$80` is louder on the left (L/R energy 1.23) and `$82` is louder on the right (0.79). `$81` and `$C0` stay near 1.0. The music under them keeps the ratio from going to silence on the quiet side.
- One frame ended with the PC at `$001A` (the YM status poll) and `$1FFD` = `$80`. The next frame still ran, so `StopZ80` got out of that retry.
- Peak 10,191.

Soak, on a fresh copy of the save: continue as above, then `--fuzz 1 2000` through frame 40,000. `stopped after 40000 frames`, no `FATAL` line, peak 19,495, 35.4 s (~1,100 frames/s on this machine).

Pipeline, after the code change, from `src/`:

- `python tools/build_disasm.py` → `OK: byte-identical (0711080e968490a6b8c5fafbb9db3e62ba597231)`
- `python tools/validate_decoder.py` → 19,261/19,261 on length, mnemonic and bytes

`tools/emit.py`, `tools/resolve.py` and the recompiled C were not modified and were not re-run.

## Audio findings

**Timers.** Every 68000 read of `$A04000` tests bit 7 only (the busy flag). Nothing reads the timer flags. Over the title and the 4,000-frame continue, registers `$24`–`$27` were written zero times. ymfm's default interface ignores `ymfm_set_timer`, so a timer would not expire if a song did program one. Nothing in this game looks at the result. Left as it is.

**Busy flag.** The same default interface reports the chip as never busy. The Z80's status poll and the 68000's wait each take one pass. The drum rate comes from the `djnz` delay, not from that wait. A real busy gap is a handful of cycles against a sample period of a few hundred. Not changed.

**When the registers land.** DAC writes are interleaved with the samples, as above. FM and PSG writes from the 68000 are still applied at the start of the frame's audio, all of them, and the samples follow. A part that depended on a write landing mid-frame can still be early. There is no emulator recording here to compare tempo or instruments against, so this is unheard.

**PSG.** No reference WAV or VGM, so tone and noise were not compared by ear. The volume steps are the stage 5 table (about 2 dB, 1,800 down to 0). The countdown keeps a period of N for N+1 PSG clocks before it toggles, one longer than the usual SN76489 reload, which flattens short periods. It was left alone: changing it moves every note, and there is no recording to check it against. Noise is a 16-bit shift register, white noise from taps 0 and 3, periodic noise from tap 0.

**DC blocker.** Still `y = x - x_prev + 0.995 * y`. The drum bytes are shifted down to 7 bits, so they sit in one half of the DAC and the high-pass takes the offset out. The title hits decay over about 40 ms instead of becoming a click. It does not sound, from the numbers, as if the bass of the hit is being stripped. Kept.

**HV counter.** Not touched. No new evidence.

## Packaging

Not started. `runtime/` is still in the tree, unbuilt. No files were deleted.

## Open questions

1. Please listen: the title theme, and a battle. Battle is where the drums are supposed to be obvious, and headless never reached one. The playback loop is the same for every command; only `$C0` was checked sample-for-sample against its length.
2. The PSG period is one clock long. Say if you want that corrected once there is a recording to compare.
3. Say if `runtime/` and the PSIV-only tools should be deleted, and if packaging (AppImage, gamepad, saves under `~/.local/share`) is next.
