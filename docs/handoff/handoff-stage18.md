# Handoff, stage 18: the music pack converter

Written 2026-12-26. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

The owner's words (`TODO.md`): "A bundled tool that converts a music pack: point it at a folder with the 23 files and it
renames them and converts them (MP3 or another format) to WAV. On any error, unsupported format or file it cannot match
to one of the 23 songs, it stops and says what was wrong."

It is the last item of the owner's list of 2026-12-25.

## Decide with the owner first

- Where it lives: a button in the launcher, a command-line tool, or both. And on which builds (AppImage, APK, Switch).
- Which input formats. The port reads only WAV, so each other format needs a decoder: a library built in (which works on
  every build) or a program such as `ffmpeg` found on the machine (desktop only). Say what each choice costs, licences
  included.
- How a file is matched to a song: by a number in its name, by the song's title, or both; and whether the owner can
  match by hand what the tool cannot.
- "A folder with the 23 files": must all 23 be there, or is a partial pack fine? The game plays its own song for any
  that is missing.
- Where the result goes (installed as a pack, or a folder of the owner's choosing), and what happens if a pack of that
  name is already there.
- Loop points: carry over a `.cue`, `music.ini` or WAV `smpl` loop if present, or leave looping to the whole file.

## What is already known

- The port's loader is `wav_load` in `climatrol/music.c`: RIFF WAVE, 1 or 2 channels, 8000 to 192000 Hz, PCM 16, 24 or
  32 bit or float 32, at most 64 MiB a file.
- Files are named by song id in hex, `81.wav` to `97.wav`. The titles are `k_songs` in the same file, in id order.
- `music.ini` can rename a file and set `loop`, `start` and `gain` (`ini_lookup`).
- Packs are folders under `~/.local/share/climatrol/mods/music/`. `climatrol/mods.c` installs a `.wav` or a `.zip` of
  WAVs, with caps: 64 files, 16 MiB a file and 64 MiB in all for a zip. **Check** these against a full pack converted
  from MP3, which is far larger than the MP3s.
- The three installed packs' `music.ini` and `.cue` files show how other people name these songs (for example
  `15-Prologue` for `8f`, which `k_songs` calls "Dream"). Matching by title needs those other names.
- **Not checked:** what `tools/music/` does, and whether the launcher's file dialog can choose a folder on each build.

## Build and check

The host is immutable: build in the `grok-box` distrobox (`distrobox enter grok-box -- ...`). No change to the
disassembly is expected. If there is one, or `tools/build_edition.py` changes, run these one at a time
(`validate_decoder.py` exits 1 on two length failures that were there before, so `&&` silently skips the rest):

    python3 tools/build_edition.py
    CLIM_EDITION=rt python3 tools/validate_decoder.py
    CLIM_EDITION=rt python3 tools/resolve.py
    CLIM_EDITION=rt python3 tools/emit.py
    cmake --build build/cmake

- AppImage: `bash packaging/build-appimage.sh`.
- Unit tests are `build/cmake/clim_*_test`; run them directly (`ctest` fails to start in the box).
- Headless: `climatrol_headless rom/climatrol.bin --sram FILE --music DIR --wav FILE ...`. It writes to the save file,
  so give it a copy, with its `.stats`, `.times`, `.kills` and `.map`.
- Test with files made for the test (tones), not with anyone's music.

## Pushing

`git push origin main`. If the submodule `disasm/ps2-retranslation` changed, push it first to the owner's fork
(`git -C disasm/ps2-retranslation push fork HEAD:climatrol`); its `main` tracks ExcalZ's repository, never push there.
Never push to `upstream`.

## State at the start

- Pushed: chest contents on the dungeon map. The owner saw it and approved it (device not recorded).
- No recorded test by the owner: saving the music choice, hours played, the Stats screen, location in save details.
- The APK and Switch builds are older than the music, Load and chest changes.
- `docs/images/03-field-menu.png` shows neither the Music nor the Load row; `10-dungeon-map.png` shows the old panel.
- The owner's saves and music under `~/.local/share/climatrol/` are theirs: only read, or work on a copy.

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs or music.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.

## When done

Convert a test folder, check each failure stops with a clear message, play the result headless, rebuild the AppImage and
say how to test. Do not commit until the owner has tested it.
