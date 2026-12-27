# Technical notes

To build and play, start with [BUILDING.md](BUILDING.md).

## Rebuilding the stock cartridge

Rebuild the cartridge from a clean checkout plus your own dump. This needs
Python 3.11+, gcc, and Wine. The disassembly matches Macro Assembler AS
1.42 Beta build 89 (`asw.exe` in the submodule); a newer `asl` does not.

```
git submodule update --init
python tools/build_disasm.py "path/to/Phantasy Star II (USA, Europe) (Rev A).md"
```

That checks the dump, reassembles with every retranslation option at 0 and the
original US script, prints the SHA-1, and writes `build/disasm/ps2.lst`.
`python tools/prepare_rom.py` does only the check-and-copy step.

## Analysis pipeline (stages 3-4)

From the same checkout, with `rom/climatrol.bin` in place (run the commands inside a
container that has Wine; each step reads `game.toml`):

```
python tools/prepare_rom.py "path/to/dump.md"   # 1. check the dump, write rom/climatrol.bin
python tools/build_disasm.py                    # 2. rebuild byte-identical, write build/disasm/ps2.lst
python tools/validate_decoder.py                # 3. 68000 decoder round trip (asw.exe under Wine)
python tools/resolve.py                         # 4. analysis/functions.json, indirect_targets.{json,md}
```

`validate_decoder.py --asm asl` uses `asl` from `PATH` instead; the result is the
same. Hand-resolved jump sites live in `analysis/manual_targets.toml`.

## Building and running the port (stage 5)

The port is the recompiled game plus a small runtime in `climatrol/` (68000 core, bus,
VDP, frame loop, YM2612 through ymfm, a PSG, SDL3 and headless front ends). The
older `runtime/` directory is PSIV's and is no longer built.

```
git clone --depth 1 https://github.com/aaronsgiles/ymfm third_party/ymfm   # once; BSD-3; not committed
git clone --depth 1 https://github.com/floooh/chips third_party/chips     # once; zlib; not committed (Z80: chips/z80.h)
python tools/build_edition.py                          # 5. the game (retranslation + field Save) and its delta from Rev A
CLIM_EDITION=rt python tools/resolve.py                # 6. its function map
CLIM_EDITION=rt python tools/emit.py                   # 7. recompile to build/gen-rt/clim_*.c
cmake -S . -B build/cmake -G Ninja && cmake --build build/cmake
build/cmake/climatrol rom/climatrol.bin [save.sram]              # play: arrows, Z/X/C = A/B/C, Enter = Start, Esc quits
build/cmake/climatrol_headless rom/climatrol.bin --frames 1500 --shot build/shots --every 100
```

The port runs one game: ExcalZ's retranslation with Map, Bestiary, Stats, Music and Save rows in the field menu. The player supplies only
the Rev A ROM; the difference from it is compiled into the port and applied in memory.

The battery save is `$XDG_DATA_HOME/climatrol/climatrol.sram`, or
`~/.local/share/climatrol/climatrol.sram` when `XDG_DATA_HOME` is unset. A save path
on the command line is used instead. The file is the game's 8 KB (8 slots of
1,024 bytes), the same as an emulator's `.sram`, written via a temporary file
in that directory and then renamed. A 16 KB every-byte image is also read.

**Saving in the field.** Save is the last row of the field menu. It opens the game's own save-slot window, asks
before writing over a used slot, and writes the game's own save format; Continue puts the party where it
stood. The menu only opens on the map screen, so there is no Save inside buildings, battles or scenes.

**Bestiary.** Below Map in the field menu. It lists the enemies the party has met in this save slot, with their stats and how
many have been defeated (left and right turn the page). C shows the highlighted enemy's picture, drawn by
the port from your ROM; C or B puts it away. While it is up, left and right choose Idle, Attack or Technique. The counts are not in the 8 KB save, which is full:
they are in `<save>.kills` beside it. Copy both files, or the bestiary starts over. They reach the file
when the game is saved.

Keys in the game are the arrows, Z/X/C for A/B/C, Enter for Start, Esc to quit,
and F10 to return to the launcher. A gamepad is read at the same time, and one
plugged in later is picked up. The D-pad and the left stick both move; the
stick ignores its center 8,000 counts. On Android, a Nintendo-layout pad can arrive with its buttons traded
(bottom confirms, top talks): set Settings > Button layout to Nintendo. West is A, south is B, east is C and
Start is Start, the same places as Z, X, C and Enter. C confirms and B cancels.
Hold Start for 1.5 seconds to return to the launcher. F11 toggles fullscreen.
When the touch buttons are showing, MENU in the corner returns to the launcher.

On a touchscreen, a D-pad and A, B, C and Start are drawn in the black bars
when the window is wider than 320:224, and over the picture otherwise. They
show when the touchscreen is the active input, hide while a gamepad is used,
and hide for four seconds after a physical key. `touch_opacity` in the window
config is 0 to 100 and defaults to 65.

The window remembers its size and fullscreen state in
`$XDG_CONFIG_HOME/climatrol/config.ini`, or `~/.config/climatrol/config.ini`.
The keys are `width`, `height`, `fullscreen`, `integer_scale`,
`touch_opacity` and `swap_buttons` (the Button layout row). A missing file or a bad value uses 960×672 in a window.
`integer_scale=1` uses whole multiples of the frame. The frame is 320×224
unless widescreen is on, as below.
`--fullscreen`, `--windowed` and `--scale N` (1 to 8) override the file for
that run. `--help` prints the options.

`config.ini` also holds `widescreen` (`off`, `16:9`, or `21:9`), `battle_detail` (`1`
shades the party's battle sprites in more colour; off unless set), `rom_path`,
`save_dir`, `music_on` and `music_pack`. A missing file, an unknown key or a value this port does not accept
keeps that field at its default. Widescreen defaults to 16:9 and music to off. An empty `rom_path` means
`climatrol.bin` in the data directory. An empty `save_dir` means the data directory.

## Launcher

`climatrol` with no ROM argument opens the launcher. `climatrol ROM [SAVE]` starts the
game, which is what the tests use. `--launcher` opens the launcher even when
a ROM is given. `--play` skips it when the configured ROM is valid.
`--launcher` wins over `--play`. On Android the launcher always opens, with
Start game focused.

Start game stays disabled, with a one-line reason, until the ROM is 786,432
bytes and the header checksum matches the byte-identical rebuild
(`tools/prepare_rom.py` writes `rom/climatrol.bin`; `tools/build_disasm.py` rebuilds
it and checks the SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231`).

The launcher's art and pixel font are drawn by the port itself (`climatrol/launcher_art.c`); none of it comes from
the game. It scales in whole pixels with the window, and a page widens to show long file paths, shortening
them from the left only when the screen is too narrow.

Main has Start game, Widescreen, Settings, and Quit. Settings has the ROM, the save folder, Music (Off or an
installed pack), Add music from a file and from a folder (`climatrol/convert.c`), battle sprite detail, integer scale, fullscreen on the desktop, touch opacity when a touchscreen is
present, and the version and credits. Arrows move. Enter or C confirms. Esc or X goes back. A pad uses the
same faces as the game: south goes back, east confirms. A tap selects a row. Back from Settings goes to
Main. Back from Main quits on the desktop. On Android it saves and moves the app to the background.

Choosing a ROM on the desktop stores the path and does not copy the file. On
Android the file is copied into the app's files directory as `climatrol.bin` after
it checks out. A bad file is removed and the previous choice stays. Choosing
a save folder never moves or deletes the old save. If the new folder has no
save and the old one does, the launcher asks before copying, and the
row says which file will be used. A save path on the command line locks that
row for the run. On Android the save folder is the app's files directory and
cannot be chosen. Copy save writes the save through the system save dialog.

On the desktop, music is added from a folder, a zip, 7z or rar archive, or one `.wav` (`docs/FEATURES.md`). On
Android it is one `.wav` or a `.zip` of WAVs. The game reads WAVs of 16, 24, or
32-bit PCM, or 32-bit float, any rate, mono or stereo. A pack is stored
under the data directory as `mods/music/<name>/`. Song files are named by the
hex id, such as `81.wav`. `music.ini` in that folder can set the file name,
loop, start, and gain. A WAV `smpl` loop is used when the ini does not set
one. The file starts, fades, pauses, and stops with the game's song. Sound
effects stay on the chips.

The field menu's Music row opens a window drawn by the port (`climatrol/musicscreen.c`). A pack chosen part way
through a song starts its file the same time into it, wrapped by the file's loop, counted in output samples from
the game's request. Packs differ in intro, tempo and loop, so the same time is not always the same bar. Turning
packs off gives back the operator levels and the DAC enable the muting overwrote. `CLIM_MUSIC_LOG=1` prints each song id and its
name.

The time each save slot last changed is written to a `<save>.times` file beside
the save. Nothing displays it at present.

Dropping a ROM on the desktop window selects it. After a game, the launcher
opens on Main.

## Widescreen

`off` is the old 320-wide picture. `16:9` presents 400 pixels and `21:9`
presents 532. Only the logical frame changes. A 256-wide mode does not widen.

Level (field) screens draw the side bars from the map in RAM
(`climatrol/widemap.c`), the way the game draws its own columns: the layout, the
chunk table, and the camera. The game streams only a 320-pixel view into the
VDP planes, so the name table beyond it is stale and is not used. A map that
wraps (the world maps) wraps in the bars; past the edge of one that does not
(towns, dungeons), the bars show the backdrop. Fixed 512x256 screens keep their
plane. This holds only while no window, the pause flag, or a scripted scene is
up. The title, battles, menus, and cutscenes stay 320 wide, centred, with a
backdrop-coloured border, and so do the insides of buildings: a room is smaller
than the screen, and the map RAM past it still holds the last town.

Sprites follow the bars. The game drops an object a little past the screen
(64 pixels left, 32 right) and, in the shipped code, the moment it is left of
the camera. While a widescreen field frame is shown, `clim_cull_x`,
`clim_cull_lo`, and `clim_cull_hi` (`climatrol/wide.c`, wired in through `HOOKS` and
`IMM_OVERRIDES` in `tools/emit.py`) measure the object from the camera as a
signed distance and widen the limits to the bars. With widescreen off they
return the shipped numbers. Changing the tables needs `python tools/emit.py`.

## Clouds and battle sprite detail

Both are drawn by the port over the composed picture, only read the game's memory and keep no game art.
`climatrol/clouds.c` makes its pattern from noise and tints the lines on Motavia and in its towns.
`climatrol/battler.c` finds each party member's sprite pixels by their art tiles, sorts them into hair, armour,
cloth and skin by palette colour (a table for each character), and shades each run as a rounded form. It is the
`battle_detail` setting; `climatrol_headless --battle-detail` turns it on for a test.

## Fast forward

Tab cycles 1x, 2x, 4x (the right shoulder button on a pad; the `>>` button beside MENU on touch). The game's
logic and picture run that many frames for each one shown. The sound driver, which is 68000 code in the ROM and
runs once a frame from the VBlank handler, is skipped on the frames that are not shown (`clim_sound_tick` returns
non-zero and `SKIPPING` in `tools/emit.py` makes the routine return at once), so the music and the sound effects
keep real time. What the game queues for the driver on a skipped frame waits for the next frame that runs it, so
at 4x a very quick effect can be dropped when the game queues a second one first. The speed is not saved; each
start is 1x. `climatrol_headless --speed 2` prints the game frames and the driver's ticks at the end.

## Headless options

`climatrol_headless` takes the Rev A ROM, `--sram FILE`, `--wide off|16:9|21:9`, `--speed 1|2|4` and `--music DIR`
(and the testing options below).

On Android the ROM, the save, and `config.ini` live in the app's private
files directory instead of `$HOME`. The desktop `rom_path` and `save_dir` are
not used there. Back during a game saves and moves the app to the background.
Back on the launcher goes up one page, or backgrounds from Main. The picture
is letterboxed or integer-scaled inside the display's safe area, at the width
widescreen selected.

## Android

`packaging/build-apk.sh` writes `dist/climatrol-arm64.apk`. It is a local
side-load for arm64, package `local.climatrol`, minSdk 24, targetSdk 35.
The activity is debuggable so the save can be copied with
`adb exec-out run-as local.climatrol cat files/climatrol.sram`.

```
bash packaging/build-apk.sh third_party/SDL3-3.4.22
adb install -r dist/climatrol-arm64.apk
```

The SDK default is `~/android-sdk` (platform `android-35`, build-tools
`35.0.1`, an NDK). If `java` is not on `PATH`, the script uses
`/usr/lib/jvm/java-17-openjdk` when that tree exists. The first run creates
`~/.climatrol-keys/climatrol.jks` and `~/.climatrol-keys/climatrol.pass`. Keep both: an update
installs only over the same key.

The APK does not contain a ROM, a save, or the generated C sources. What it
bundles, with the licence text in the assets:

- this port, GPL-3.0 (`LICENSE`)
- SDL 3.4.22 as `libSDL3.so`, zlib
- Andre Weissflog's chips (`z80.h`), zlib
- Aaron Giles's ymfm, BSD-3-Clause
- Noto Sans Regular, SIL OFL 1.1 (`assets/NotoSans-Regular.ttf` and `assets/OFL.txt`)
- ExcalZ's retranslation, MIT, and the other credits (`assets/NOTICE.md`)

Launcher icons are scaled from `packaging/climatrol.png`. Noto Sans Bold
is in `res/fonts/` with the same licence and is not packed into the APK.

## AppImage

`packaging/build-appimage.sh` writes `dist/*.AppImage`. Run it inside grok-box:

```
distrobox enter grok-box -- bash packaging/build-appimage.sh
```

The script downloads linuxdeploy (MIT) into `third_party/linuxdeploy/`, which
is not committed, and bundles the SDL3 it linked (zlib) plus the libraries
linuxdeploy copies. It also packs Noto Sans Regular and `OFL.txt` under
`usr/share/climatrol/`. The launcher draws its own pixel font and does not
read it. The AppImage does not contain a ROM or the generated C.
`packaging/climatrol.png` is an original mark drawn for this port.

PCM drums are the Z80 program `LoadPCMDrums` copies into sound RAM, run on floooh's `z80.h`
and mixed through the YM2612 DAC. `climatrol_headless` takes `--press BTN@FRAME+LEN`,
`--fuzz SEED FROM_FRAME`, `--wav FILE` and `--music DIR`.
`climatrol_headless_trace` prints registers at the blocks named in `CLIM_TRACE_PC=hexaddr,...`.
