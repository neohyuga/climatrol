# PSII recomp, stages 1–2

Local commit `2c9b68d` on `src/` (`main`), author `neohyuga <4462186+neohyuga@users.noreply.github.com>`. Nothing was pushed.

The work is in this directory (`psii-recomp/`), which already held `handoff.md` and the owner's dumps. `src/` is the PSIVRecomp fork. `~/Games/PhantasyStarII/` was not created.

## One command

From `src/`, with the submodule checked out:

```
python tools/build_disasm.py "path/to/Phantasy Star II (USA, Europe) (Rev A).md"
```

Wine and gcc have to be on `PATH`. The command checks the dump, writes `rom/psii.bin`, pins the retranslation, assembles, and prints:

```
OK: byte-identical (0711080e968490a6b8c5fafbb9db3e62ba597231); listing at build/disasm/ps2.lst
```

`python tools/prepare_rom.py` does only the check-and-copy. A second run with `rom/psii.bin` already in place is `python tools/build_disasm.py`.

Verified twice from a deleted `build/` and `rom/`. Both runs printed that SHA-1. `tools/listing.py` parses the listing: 86,387 lines with bytes, 7,249 labels. `git status` in `src/` is clean. `git check-ignore` covers `rom/psii.bin`, `build/disasm/ps2.lst`, and `build/disasm/psii-built.bin`. The commit adds no `.bin`, `.gen`, or `.smd` file.

## What changed

| File | Why |
|---|---|
| `.gitmodules` | `disasm/ps4disasm` (squidfeatures/ps4disasm) removed. `disasm/ps2-retranslation` added. |
| `disasm/ps4disasm` | Submodule gitlink deleted. |
| `disasm/ps2-retranslation` | ExcalZ/ps2-retranslation pinned at `6e1e643` (tag v1.0.6, 2026-12-08). |
| `game.toml` | Cartridge name, product code, size, SHA-1, CRC32, and every path the stock rebuild uses. |
| `tools/game.py` | Loads `game.toml`. |
| `tools/prepare_rom.py` | Accepts `.bin` / `.md` / `.gen` / interleaved `.smd`. Writes `rom/psii.bin` only when the hash matches `game.toml`. |
| `tools/build_disasm.py` | Copies the retranslation under `build/`, pins options, restores US text, assembles with `asw.exe` under Wine, runs `ps2p2bin`, and compares to the ROM. The submodule stays clean. |
| `.gitignore` | `roms/` added next to the existing `rom/`, `build/`, `dist/`, and `*.bin` rules. |
| `README.md` | A short PSII banner and the command above. The rest of upstream's README is still there. |

`runtime/`, `CMakeLists.txt`, `tools/version.py`, `tools/listing.py`, `tools/validate_decoder.py`, `tools/resolve.py`, `tools/emit.py`, and `tools/program.py` are unchanged.

The stock procedure follows `tools/checkstock.py` in the ExcalZ tree:

1. Every `name = 1` in `PSII_Disasm/ps2.options.asm` becomes `name = 0` (31 lines). Values that are already 0 stay 0.
2. `tools/gentext.py --all` rewrites the script with each `en` set to its `us`.
3. `AS/win32/asw.exe -xx -c -E -A -L ps2.asm`, then `ps2p2bin` compiled from `AS/ps2p2bin.c`.

`diafont.py` and `mirrormaps.py` are not required for this match. They still run in ExcalZ's own `sourcebuild.py`, including during `checkstock.py`, but the clean rebuild above matches without them. With the options at 0 those generated files are not in the image.

`gentext` prints `stock overflow kept: loc_2019E: the message expands to 1056 bytes in text_buffer (at most 704)` even with `en` equal to `us`. The image still matches Rev A, so that overflow is part of the stock cartridge.

## Assembler and container

Host is Bazzite. Packages were installed inside the existing distrobox container `grok-box` (Arch Linux), not with `rpm-ostree`.

```
sudo pacman -Sy --needed git gcc make wine
```

| Tool | Version |
|---|---|
| git | 2.56.1 |
| gcc | 16.2.1 20260810 |
| Python | 3.14.8 (`tomllib`, so 3.11+ is enough) |
| Wine | 11.23 |
| Assembler that matches | Macro Assembler AS 1.42 Beta build 89, `PSII_Disasm/AS/win32/asw.exe` (PE32). `AS_MSGPATH` points at `AS/win32`. |
| p2bin | `gcc -O2 -w -o ps2p2bin AS/ps2p2bin.c` |

ExcalZ's `tools/sourcebuild.py` calls `AS\win32\asw.exe` and `ps2p2bin.exe` with Windows path syntax, so `checkstock.py` cannot be launched unchanged on Linux. The rebuild uses the same flags and the same `asw.exe`.

`asl` 1.42 Beta build 212 (flamewing; the binary already built for the PSIV port at `~/Games/PhantasyStarIV/tools-asl/bin/asl`, also copied to `~/.local/bin/asl` in the container) was tried on the stock tree and on lory90's disassembly with `revision = 2`. Both images miss the ROM. In the lory90 build, `PCMDrums` lands at `$BDB8C`. Build 89 and the cartridge put it at `$BDC2A`. The same shift shows up in the ExcalZ stock build (`$BDB8A` versus `$BDC2A`). The source's own comment calls that label `loc_BDC2A`.

How each project produces a listing:

- PSIVRecomp: `asl -xx -c -E -A -L -q -i . ps4.asm` on Linux, or `AS/win32/asw.exe -xx -c -E -A -L` on Windows, then a custom `p2bin`. Output is `build/disasm/ps4.lst`.
- ExcalZ: `asw.exe -xx -c -E -A -L ps2.asm`, then `ps2p2bin`. `checkstock.py` assembles twice and keeps the second listing, which matches the retranslation source. This stage keeps the first listing, the one that matches Rev A: `build/disasm/ps2.lst`.
- lory90's `linux_build/build.sh` (in the loose `ps2disasm/` tree next to `src/`, not in the fork) rewrites include paths and calls `asl`. That script was not used for the matching build.

`tools/listing.py` already accepts the asw column layout (20-column byte field once line numbers hit 6 digits). The new listing is that layout.

The PCM drum block is wrapped in `listing off` (`sound/ps2.pcm_drums.asm`). Those Z80 instructions are not in `ps2.lst`. The rest of the sound driver in the ExcalZ tree is `dc.b` data on the 68000 side, with `z80ptr` words. The parser therefore reports 86,387 lines, all marked 68000.

## ROM

Owner's Rev A zip, file `Phantasy Star II (USA, Europe) (Rev A).md`, extracted to `roms/` (outside `src/`, and ignored if it were inside).

| | |
|---|---|
| Size | 786,432 bytes |
| SHA-1 | `0711080e968490a6b8c5fafbb9db3e62ba597231` |
| CRC32 | `904FA047` |
| MD5 | `0fa38b12cf0ab0163d865600ac731a9a` |
| Header | `SEGA MEGA DRIVE`, `(C)SEGA 1990.JAN`, product `GM 00005501-02` |

That is lory90's `revision = 2` ("second US release") and the hash of `ps2original_en02.bin` in the loose lory90 tree. ExcalZ's README calls this the US release (Rev A) that `checkstock.py` reproduces. The other zip in this directory is the first US/Europe release, `GM 00005501-01`, CRC32 `0D07D0EF`, SHA-1 `fcd032ded2235171f51db316ad1b7688fbbdafe4`. It was not used.

## Licenses

PSIVRecomp is GPL-3 (`src/LICENSE`). Forking and modifying it for this port is allowed. A public fork would stay under GPL-3. Nothing was pushed.

ExcalZ `LICENSE` is MIT for the tooling, the translation edits, and the docs. The closing paragraph still says "Phantasy Star IV" and `ps4disasm/vwf/`. That reads as a copy from their PS4 retranslation. `NOTICE.md` is the PS2 notice and is the one that matches this tree.

`NOTICE.md` says `PSII_Disasm/` is lory90's disassembly, no formal license, non-commercial, via the disclaimer in the disassembly README. Commercial use is prohibited. The same author's PS4 disassembly is already the submodule PSIVRecomp ships. This stage uses the PSII disassembly the same way: a non-commercial port, no ROM in the repo. That does not forbid the plan, so the work continued. The MIT grant does not cover the disassembly or the game. Phantasy Star II remains SEGA's.

Macro Assembler AS is Alfred Arnold's assembler, with the notice in `NOTICE.md`. The `asw.exe` used here is the copy vendored in the disassembly.

## PSIV assumptions left for later stages

Listed only. None of these were changed.

### `tools/version.py`

Still the PSIV cartridge table. `PSIV_VERSION` selects `us` / `jp` / `rt`. USA SHA-1 `bc7ff6d6a8408f38562bc610f24645cad6c42629`, Japan `9d330d5e395b7caae11fae92f71d259b8391904b`. Paths are `rom/psiv.bin`, `build/disasm/ps4.lst`, prefixes `F` / `J` / `R`, and C tables `psiv_functions_us`, `psiv_functions_jp`, `psiv_functions_rt`. `prepare_rom.py` and `build_disasm.py` no longer import this module. `program.py`, `resolve.py`, and `emit.py` still do.

### `tools/validate_decoder.py`

Hardcoded `disasm/ps4disasm`, `build/disasm/ps4.lst`, and `rom/psiv.bin`. On Linux it reassembles the decoder's text with `asl` (or `~/.local/bin/asl`) and links with `p2bin -r $0-$2FFFFF` (a 3 MB window, PSIV's size). On Windows it expects `disasm/ps4disasm/AS/win32/asw.exe`. The `0(an)` displacement patch is there because `asl` rewrites a zero displacement. Our matching listing was produced by asw build 89, and `asl` build 212 does not rebuild this ROM.

### `tools/listing.py`

Format-only. It already understands asw versus asl column widths, macro expansions, and `cpu Z80` / `cpu 68000`. Safe to keep. It will not see the PCM block while that block is under `listing off`.

### `tools/program.py`

Reads `version.ROM` and `version.LST`. The RAM-vector comment names PSIV's HInt vector as `$FFECB0` (`HInt_Jump`), with the target written at `vector+2` (`HInt_Addr`). Indirect targets come from `resolve.py`. Trap #n uses the 68000 vector table.

### `tools/resolve.py`

A 68000 value tracer described as Phantasy Star IV. Output paths come from `version.ANALYSIS` (`analysis/`, or `analysis/jp` for `PSIV_VERSION=jp`). It records stores to RAM and treats `vector+2` as the HInt-style target. There is no PSII jump-table list. The handoff expects those tables to need the most hand fixes.

### `tools/emit.py`

Writes `build/gen/psiv_funcs.h`, `psiv_NN.c`, and `psiv_table.c`. Hooks, each checked against a PSIV label, byte offset, and instruction:

| Label | Offset | Instruction it requires | C hook |
|---|---|---|---|
| `WaitForVInt` | 4 | `tst.b ($FFFFEF12).w` | `psiv_wait_vblank` |
| `UpdateSound` | 0 | `lea ($FF5000).l, a6` | `psiv_sound_tick` |
| `FieldObj_Move` | `0x26` | `bsr.w {FieldObj_DoTileCollision}` | `psiv_field_step_dir` |
| `loc_4785C` | 0 | `move.b #$3, ($FFFFECE5).w` | `psiv_field_step_begin` |
| `loc_4335C` | 0 | `move.w #$11, ($FFFFEC28).w` | `psiv_savepage_title` |
| `loc_435B4` | 0 | `move.b ($FFFFEF03).w, d0` | `psiv_savepage_pick` |
| `loc_43848` | 0 | `move.b ($FFFFEF03).w, d0` | `psiv_savepage_pick` |
| `loc_593D4` | 0 | `move.w #$2, d0` | `psiv_savepage_list` |
| `TransferToSRAM` | 0 | `lea ($FFFFF002).w, a0` | `psiv_savepage_store` |
| `loc_7EF0` | 0 | `lea ($FFFF0000).l, a1` | `psiv_battle_formation` |

`psiv_wait_vblank` and `psiv_sound_tick` are marked essential. Widescreen immediates override `subi.w #$41, d4` / `cmpi.w #$17F, d4` in `Battle_FillSpriteAttributes`, `Field_FillSpriteAttributes`, `loc_44BE0`, and `loc_44D02`. `LABEL_ALIASES` maps `Battle_FillSpriteAttributes` to `loc_368B4`.

### `CMakeLists.txt`

Project name `psiv_recomp`. It globs `build/gen/psiv_*.c` and links the PSIV runtime, including `algol`, `algol2`, `snesbank`, `fpview`, `walkto`, `hdtext`, `smooth`, and `scalex`.

### `runtime/`

- `cart.c` `cart_identify` accepts only a 3 MB or 4 MB image and matches PSIV SHA-256s: USA `511f35cc11f88316f8b8940e28ab298bd75a4da193672a80172884d6eb913b6a`, Japan `6d801976c03613156864b8436d3c37fdfb14b3895c2c3fccb24e458aa81d1106`. PSII Rev A is 768 KB, so this function returns "unknown" for it. `CART_USA` / `CART_JAPAN` / `CART_RT` and `romaddr_jp.h` are the PSIV address map.
- `m68k.h` / `m68k.c` call `psiv_functions_us`, `psiv_functions_jp`, and `psiv_functions_rt`. A jump into RAM is treated as a `jmp` trampoline, which is how PSIV's HInt vector works.
- `bus.c` describes ROM as `$000000-$2FFFFF`. SRAM is the odd bytes of `$200001-$203FFF` while `$A130F1` bit 0 is set, 8 KB (`BUS_SRAM_SIZE`). The save mark it looks for is the string `PHANTASY STAR 4`. ExcalZ's `tools/md/expand.py` says PSII uses that same SRAM window. The mark, the slot layout, and the 8 KB import formats are PSIV's.
- `savepages.c`, `autosave.c`, and `arena.c` write or require `PHANTASY STAR 4` and PSIV's multi-slot / boss-arena save layout.
- `hdtext.c` and `uikit.c` branch on the PSIV Japanese cartridge and PSIV character names. `panels.c` uses PSIV party names.
- Sound, widescreen, Algol (`runtime/algol.c`, `algol2.c`), the SNES music bank, first-person view, diagonal walk, smooth scaling, and the sprite-mod path are PSIV enhancements hung off the hooks above. The handoff leaves this layer alone until stage 5, which is also when battery-backed PSII saves are supposed to be checked against the real game.

## Left outside the fork

This directory also contains `ps2disasm/` (a lory90 checkout) and both owner zips. `ps2disasm/` includes `ps2original_en01.bin`, `ps2original_en02.bin`, `ps2original_ja.bin`, and `ps2original_pt.bin`. None of that is in `src/`. A git repo created on the parent directory would need to keep ignoring it.

## Open questions

- A newer flamewing `asl` may have grown a switch that restores build 89's `org` / `padding` behavior after `cpu Z80`. None was found. Wine plus the vendored `asw.exe` is the combination that matches.
- `checkstock.py` on Windows also runs `diafont.py` and `mirrormaps.py` before assembling. The matching Linux rebuild skips them. If a later retranslation option starts including those outputs even at option 0, the stock build has to grow those steps.
- The retranslation-as-a-build-flag work is stage 7. `game.toml` has no second cartridge yet. The first US release (CRC32 `0D07D0EF`) is a different image and is not a stock target of this ExcalZ tree.
- ExcalZ's `LICENSE` still names Phantasy Star IV. `NOTICE.md` is the PS2 text. Worth a note to the owner before anyone files that upstream.
