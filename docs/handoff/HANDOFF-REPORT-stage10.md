# PSII recomp, stage 10 (mods, music packs, save dates)

No commits. Nothing was pushed. `HEAD` is still `2a49162` (`Stage 9: document the launcher, widescreen, and cheats.`). The branch is 20 commits ahead of `origin/main`, the same count as the end of stage 9. Scope taken from `handoff-stage10.md`. Nothing in `runtime/` or the PSIV tools was deleted. `runtime/` is not linked. `tools/build_android.sh` was not edited. `tools/emit.py`, `tools/resolve.py`, `tools/m68k.py`, `analysis/`, `psii/m68k.c`, and the generated C were not edited. The sound engine's 68000 driver was not edited. The hook reads the queue the driver already uses. This report sits next to the other reports, outside the git repo. The working tree in `src/` is dirty with the files below. No ROM, patched ROM, or music file was added to the tree.

## 1. What changed

The player gained a Mods page, a Saves page, a music-file mixer, a data-only IPS/BPS applier, and save-slot dates in a sidecar. "Save in dungeons" was dropped. See section 2.

| File | Change |
|---|---|
| `psii/menu.h`, `psii/menu.c`, `psii/menu_test.c` | Pages `Mods` and `Saves`. Main order is Start game, Mods, Saves, Settings, Quit. |
| `psii/settings.h`, `psii/settings.c`, `psii/wincfg_test.c` | `music_on`, `music_pack`, `xlat_on`, `xlat_patch`. A window save still keeps them. |
| `psii/launcher.c` | Draws a green row. Add from file and Add translation use the same open-file dialog as Pick ROM. |
| `psii/platform_sdl.c` | Boots through `psii_boot_prepare`. A refused patch returns to the launcher with the message. |
| `psii/platform_headless.c` | `--music DIR`, `--patch FILE`, `--mods off`. |
| `psii/run.h`, `psii/run.c` | In-memory patch after the Rev A check, edition save path, boot prepare. |
| `psii/music.h`, `psii/music.c` | WAV packs, `music.ini`, `smpl` loops, a loader thread, mix and mute. |
| `psii/sound.h`, `psii/sound.c`, `psii/ym2612.cpp` | Latch the song queue, mix in `sound_end_frame`, quiet a music FM channel. |
| `psii/frame.c` | After the cheat apply, stamp save slots when SRAM was dirtied. |
| `psii/patch.h`, `psii/patch.c`, `psii/patch_test.c`, `psii/code_ranges.h` | IPS and BPS. Code ranges are the lifted blocks. |
| `psii/slots.h`, `psii/slots.c`, `psii/slots_test.c` | Sidecar dates and the four slot lines. |
| `psii/mods.h`, `psii/mods.c` | Install under the data directory. Zip unpack is zlib. |
| `CMakeLists.txt` | Those four sources on `psii_hw`, plus Threads, zlib, and `libm`. Two new tests. |
| `README.md` | The PSII half only, above `# PSIV Recomp`. |

### Mods page

`menu.c` stays free of SDL, so `psii_menu_test` still covers it. The Mods page has two sections. Music: an on/off row, the pack name (left and right cycle the installed list, at most 8), and Add from file. Translations: an on/off row, the patch name, and Add translation. The section titles are not focusable. An empty list shows `(none)` and that row does not move. Back returns to Main with Mods focused.

Add from file accepts `.zip` and `.wav`. Add translation accepts `.ips` and `.bps`. On Android the URI is copied into `<data>/import.tmp`, installed, and the temp file is removed. On the desktop the chosen file stays where the user left it. A translation install with no ROM says `Choose a ROM first.` A patch that fails the data-only check is not kept, and the refusal is the status line. Music installs do not need a ROM.

Installed packs live in the data directory (`psii_data_dir`; on Android that is the storage root from `psii_set_storage_root`): `mods/music/<id>/` and `mods/xlat/<file.ips|bps>`. A single WAV is stored in a folder named from the file. A zip may hold WAVs and `music.ini`. Encryption (flag bit 0), `..`, absolute names, and other entries are rejected. Caps are 64 files, 16 MB each, 64 MB total. A data descriptor with zero sizes is rejected with `That archive leaves its sizes until the end. Pack it again.` `.7z` is not accepted.

The four config keys default to off and empty. They are saved with the other keys. `music_on` and `xlat_on` do nothing while the page says off: `psii_boot_prepare` applies a pack or a patch only when that switch is on and the id resolves to a file. A missing pack falls back to the English ROM and the English save.

### Music

The sound engine is 68000 code in the ROM. It writes the YM2612 and the PSG itself. There is no Z80 music driver. `tools/emit.py` already calls `psii_sound_tick` at the start of `SoundDriverInput`, before `DoSoundQueue` clears `Sound_queue` (`$FFFFD004`–`$FFFFD006`). `psii_music_on_tick` reads those three bytes there. Pause (`$FFFFD012`) and fade (`$FFFFD016`) are read in `psii_music_before_mix`, which `sound_end_frame` calls after the driver has run and before it renders the frame's samples. The file is added onto that int16 stereo buffer, resampled to `SOUND_RATE` (53267 Hz).

Queue byte 0 is ignored. `$81`–`$9F` start a song. `$E0` fades out. An id below `$80`, or `$E4` and above, stops. `$80`, `$A0`–`$DF`, and `$E1`–`$E3` are left to the chips (`$E1` is stop-SFX). A song command in the same queue wins over a leftover fade byte; an `$E0` in that same queue still sets the ramp target to 0 afterwards. A non-zero pause holds the file position, outputs silence, and keeps the music channels quiet. Writing a music id only to `Current_sound` does not start a file.

`PSII_MUSIC_LOG=1` prints one line per song request, to stderr: `music: song 81 Phantasy`, and `music: song 81 Phantasy -> /path/81.wav` when a file is found. Names for `$81`–`$97` are the disassembly titles (Phantasy through Never Dream). `$98`–`$9F` log the id with no title. The default file is lowercase `%02x.wav`, then `%02X.wav`. `music.ini` may rename it and may set `loop`, `start`, and `gain`. The ini wins over a `smpl` loop. With no loop points the whole file loops. The seam crossfades for 15 ms. Leading samples quieter than 33 are skipped only when `start` is absent. Level is 0.85, and gain is `pow(10, dB/20)`. The ramp moves `0.004` of the way toward 1 per sample, and `0.0012` of the way toward 0.

Files load on a pthread. If `pthread_create` fails, the load runs on the caller. The worker does not touch `m68k_ram`. `psii_music_shutdown` joins it. A folder change drops an in-flight load. The cache holds 4 decoded files and never replaces the one that is playing. While the switch is off, or no folder is set, the tick and the mix return without writing RAM or YM registers.

Mute runs only while a replacement file is actually playing. It covers FM and DAC tracks whose track flag has bit 7 set and bit 2 clear. PSG is left alone. FM mute is `ym_quiet_channel`: total level `$7F` and key-off. DAC mute skips data writes to `$2A` and `$2B` and writes `$2B = 0` once per frame while the hold is on. A load in progress does not mute.

### Translations

`psii_load` checks the base file for size 786432 and word-sum `0x3792` from `$200`. It then applies the patch in memory. It does not run that check again on the patched image. A failure frees the new image, leaves the previous cartridge in place, and returns 0. The message is printed and stored for the launcher.

IPS (`PATCH` … `EOF`) and BPS (`BPS1`, the variable-length numbers, crc32) both apply. The output must still be 786432 bytes, or the message is `This patch changes the ROM's size and needs its own build`. Every differing byte is compared with `psii_code_ranges` (86 ranges, 69512 code bytes) before the header checksum is rewritten. A difference inside a range is `This patch changes the game's code and needs its own build`. After that check the new word-sum is written at `0x18E`. The checksum word itself is data. A BPS whose source size or source crc does not match says `This patch is for a different ROM. It needs the Rev A cartridge.` The BPS target crc is checked on the image before the checksum word is rewritten. A source that is not Rev A says `That file is not the Rev A rebuild.`

The patch id is 8 hex digits, FNV-1a of the patch bytes (`2166136261`, multiply `16777619`). When translation is on, the save path inserts `-<id>` before `.sram` if the base name ends in `.sram`, and otherwise appends `-<id>`. An empty id copies the base path. An explicit `--sram` or command-line save is returned unchanged. The caller resolves that before the edition suffix.

No second compiled edition was built. JA, PT, and the in-repo retranslation change code (section 2). The data-only applier is still in the player and is what the headless `--patch` flag uses.

### Save dates

Dates are not written into `Win_SaveSlots`. The cartridge has no date field, and that window has no room. A text sidecar sits beside the save: `<sram>.times` (so `psii.sram.times` for the default name). The first line is `PSII1`. Then one line per slot, `0 <unix>` through `7 <unix>`. Zero means unknown.

`SaveData` writes slot `d0` at packed offset `d0 * 1024`. The port's file is the packed 8192 bytes (or 16384 raw odd bytes). Slots 0–3 are the four the player sees. Slots 4–7 are the backups written in the same save. A change to slot `i` for `i >= 4` also stamps slot `i - 4`.

On bind, the eight regions are copied into a shadow and any existing sidecar is loaded. Nothing is stamped at bind. On a later frame where `bus_sram_dirty` is set, each 1024-byte region is compared. A region that changed is stamped with `time(NULL)`, the shadow is updated, and the sidecar is written with `psii_write_atomic`. `bus_sram_dirty` is left set for the real save write. A missing path, a null SRAM pointer, or a dirty flag of 0 does nothing. A write failure logs `save times: could not update …` once and does not stop the game. The file mtime is never read.

A slot is present when the 96-byte copyright at packed offset 928 matches the ROM string at `0xD75E` and the 16-bit sum of the first 926 bytes matches the following big-endian word. The Saves page shows four rows, `Slot 1` through `Slot 4`. An absent slot says `empty`. A present slot is the party names, `Lv N`, the planet (`Motavia`, `Dezolis`, or `Algo`), and the local time `YYYY-MM-DD HH:MM`, or `unknown` when the sidecar has no positive time. The newest present dated slot among 0–3 is green (`draw_text` colour 88, 196, 120). A tie goes to the later slot. Activating a row does nothing. The note is `The newest save is green. A date appears after that slot changes.` Back returns to Main with Saves focused. `psii_slots_describe` reads the save file and the sidecar. It returns 0 when the file is missing or not 8192 or 16384 bytes. `slots.c` does not include `bus.h`. `frame.c` passes `bus_sram_dirty` and `bus_sram`.

Names are the charset2 glyphs at packed offset 864, eight names of 4 bytes, limited by the party-count word at packed 768. Level is the word at offset `$A` of the lead character's `$40`-byte block. Planet is the word at packed 858.

## 2. Findings

### No data-only translation to offer

Compared with `src/rom/psii.bin` (786432 bytes, SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231`, header word and computed word-sum both `0x3792`):

| ROM | Bytes different | Of those, in a code range | Header / computed sum |
|---|---|---|---|
| `ps2original_en02.bin` | 0 | 0 | `0x3792` / `0x3792` |
| `ps2original_en01.bin` | 16 | 0 | `0x3792` / `0x3792` |
| `ps2original_ja.bin` | 301066 | 65077 | `0x0000` / `0x0000` |
| `ps2original_pt.bin` | 47561 | 10 | `0xE964` / `0xE964` |

en01's 16 bytes are `0x11A`, `0x11B`, `0x11E`, `0x18D`, `0x17A14`, `0x17A16`, `0x17A18`–`0x17A1B`, `0x17A1E`, `0x17A20`, `0x17A22`–`0x17A25`. Same code, same checksum. It is the earlier US dump, so it is not listed as a translation. JA is a different program. PT's ten code bytes are `0x73B6`, `0x73B9`–`0x73BB`, `0xC8CA`–`0xC8CB`, `0xC8CD`–`0xC8CF`, and `0xE1A1`. JA and PT are not offered.

`src/disasm/ps2-retranslation/work/STATUS.md` describes the retranslation as a BPS against Rev A that relocates the script and inserts hooks. No translation `.ips` or `.bps` was in this tree to run through the applier. The applier still refuses a code write. `psii_patch_test` checks that sentence on a one-byte write at `0x206`, which is inside `{0x200, 0x21A}`.

### Which routine announces a song

`SoundDriverInput` calls `psii_sound_tick`, which reads `Sound_queue` before `DoSoundQueue` clears it. The headless run below logged `music: song 81 Phantasy` from that queue. Pause and fade are the bytes at `$FFFFD012` and `$FFFFD016`, read in `sound_end_frame` after the driver. `Current_sound` is not the trigger.

### Save in dungeons

Dropped. Saving is the NPC path into `SaveData` (`ps2.asm` around the calls that branch to it, and `Win_SaveSlots`). The player menu is items, techniques, stats, order, and meseta. A search of the disassembly tree for a "can't save" line found only the sentence in `handoff-stage10.md`. There is no dungeon test to override, and no Cheats-page option was added.

### Launcher mouse, APK, AppImage

The mouse path in `launcher.c` (hover focuses a row, left click acts, right click goes back, wheel moves, touch-synthesized mouse events are skipped, Back reads `Back (Esc)` on the desktop) was already in the tree. This stage linked `psii` again. Nobody clicked it. The stage 9 APK and AppImage were not rebuilt and were not launched.

## 3. What was tested

Desktop configure of `src/build/cmake` found Threads and `ZLIB` 1.3.2 (`/usr/lib/libz.so`). Then:

```
cmake --build src/build/cmake --target psii_menu_test psii_wincfg_test psii_patch_test psii_slots_test psii_headless psii
```

The first build stopped on `-Werror=discarded-array-qualifiers` in `cycle_pack`. The names argument is now `const`. The rebuild linked all six targets, including the SDL `psii`.

The four programs printed:

```
menu ok
window config ok
patch ok
slots ok
```

`psii_patch_test` uses a fake 786432-byte image whose word-sum is `0x3792`. A one-byte IPS at `0xA00` (data: the ranges leave a gap from `0x9BA` to `0xA6E`) is accepted, byte `0x206` stays 0, and the header word becomes `0x3892`. An IPS at `0x206` is refused with `This patch changes the game's code and needs its own build`. An IPS whose offset is the ROM size is refused with `This patch changes the ROM's size and needs its own build`. A BPS that changes the same data byte is accepted. A BPS with a flipped source crc is refused with `This patch is for a different ROM. It needs the Rev A cartridge.` The edition path inserts the 8-hex id before `.sram`. The BPS action length in that test is `(N - 1) << 2`, because the decoder uses `(n >> 2) + 1`.

`psii_slots_test` uses a temp directory. With no sidecar the present slot's date is `unknown`, the title contains `ROLF`, `Lv 12`, and `Motavia`, and a utimensat mtime of 1000000000 does not become the date. `dirty=0` writes no sidecar. `dirty=1` with no byte change writes no sidecar. `dirty=1` with a change dates the slot. A later `dirty=0` leaves the sidecar bytes alone. A change in backup slot 4 stamps slot 0. `describe` on a missing file returns 0.

`psii_menu_test` walks Main to Mods, then Saves, then Settings. On Mods it toggles music, cycles a pack, and checks that Add from file and Add translation return the pick actions. On Saves, slot 1 is green and shows `ROLF` and `2026-12-20 15:04`, activate returns none, and an empty slot says `empty`.

`psii_wincfg_test` saves `music_on`, `music_pack`, `xlat_on`, and `xlat_patch`, reloads them, then saves a new window size and checks those keys and `exp_mult` 4 are still there. It uses `mkdtemp` for `XDG_CONFIG_HOME` and `XDG_DATA_HOME`.

Headless, no `--sram`, `PSII_MUSIC_LOG=1`, a half-second 22050 Hz 16-bit mono `81.wav` plus `music.ini` (`loop` and `gain -6`) in `/tmp/psii-stage10/music`, and a 14-byte IPS that changes one data byte at `0xD760` from `0x47` to `0x20`. That offset sits in the gap between code ranges `{0xD5BE, 0xD75E}` and `{0xD7BE, 0xD872}`. The real ROM's `0xA00` was left unchanged for this run. The unit test still uses `0xA00` on the fake image. Command and output:

```
psii_headless rom/psii.bin --music /tmp/psii-stage10/music --patch /tmp/psii-stage10/data.ips --frames 1500 --wav /tmp/psii-stage10/out.wav
music: song 81 Phantasy -> /tmp/psii-stage10/music/81.wav
stopped after 1500 frames
audio peak 5017
```

Exit 0. No `FATAL` line. A refused patch would have made `psii_load` return 0 and the process exit 1.

Picture identity, also with no `--sram`. One run was `--mods off --music <that dir> --patch <that ips> --frames 600 --every 1`. The other was `--frames 600 --every 1` and no mod flags. Each wrote 600 PPMs. `cmp` of every pair was identical. Both logs:

```
stopped after 600 frames
audio peak 6490
```

Exit 0. No `FATAL` line. The matching peak is the mods-off run ignoring the pack: the run that actually played `81.wav` peaked at 5017.

The owner's `<your save.sram>` after the unit tests, and again after the headless runs:

```
89c7bd3c676c04199292a6a1d61c53a7e5360c2b3639e36b985ef7e8a3ab8f95
8192 bytes, mtime 2026-12-19 15:16:28.222495038 -0500
```

None of those commands were given that path.

## 4. What was not tested

- The SDL window was not opened. The mouse path and the Back label were not clicked.
- The APK and the AppImage were not rebuilt and were not launched. `find_package(ZLIB REQUIRED)` succeeded on this desktop. An Android configure was not run. If the NDK has `libz` and no CMake package file, that `REQUIRED` line would stop the configure. `tools/build_android.sh` was left as it is.
- No person installed a pack or a patch through the file dialog.
- No published translation patch was applied. The data-only proof is the synthetic IPS above and `psii_patch_test`.
- The Saves page was not looked at on a real save in the window. `psii_slots_test` and `psii_menu_test` cover the lines. Choosing a slot still does not load it.
- Zip unpack, the Android URI copy, and a failed `pthread_create` were not exercised by a run of the game.
- `.7z` is unsupported.
- "Save in dungeons" was not implemented.
