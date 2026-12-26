# Handoff, stage 19: the launcher's art

Written 2026-12-26. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

The owner's words: "redoing the art in the launcher to use more colors and less dithering."

## Decide with the owner first

- What "the art" covers: the background picture only, or also the menu windows, the cursor, the font and title, and the
  app icon (`packaging/climatrol.png`).
- The same scene (two worlds, the Climatrol tower and its weather rings, the far range, the grid floor) redrawn, or a
  new composition.
- How far to leave the Mega Drive's colours. Today every pixel of the background is one of 8 levels a channel. The
  battle backgrounds already have a second style for open-air scenes: in-between colours and very little dithering
  (`tools/make_backdrops.py`). That may be the look wanted; show one and ask.
- Show previews as pictures and let the owner pick before wiring anything in.

## What is already known

- All of it is in `climatrol/launcher_art.c`, computed at run time, with no image files and no SDL.
  `clim_art_background(px, w, h)` fills RGBA pixels; the launcher draws one of them per menu pixel and calls it again
  when the window size changes (`draw_background` in `climatrol/launcher.c`). So it has to hold up from 4:3 to 21:9.
- The dithering is `level()`: it snaps each channel to the Mega Drive's 8 levels with a 4x4 ordered pattern. It is
  most visible in the sky gradient and the glows round the planets and the tower.
- **Trap:** the stars are placed after `level()`, on pixels that test `p[0] == 0 && p[1] == 0 && p[2] <= 72`. With
  smoother colours that test no longer finds the sky.
- Smooth gradients band when each pixel is enlarged. Choose the ramp steps (or a very light dither) by looking at the
  result, not by the numbers.
- The window and text colours are the `C_*` constants in `climatrol/launcher.c`. The text has to stay readable over
  the new picture, including the key hints drawn straight on the floor at the bottom right.
- The same code draws the launcher on every build (AppImage, APK, Switch).
- The art is the port's own work: nothing taken from the game or from anyone else's pictures (`launcher_art.h`).

## Build and check

The host is immutable: build in the `grok-box` distrobox (`distrobox enter grok-box -- ...`).

- Because `launcher_art.c` needs no SDL, a small program in the scratchpad can call it and write a PPM for a preview, at
  several sizes (for example 320x240, 320x180 and 560x240).
- `cmake --build build/cmake`, then `bash packaging/build-appimage.sh`.
- Unit tests are `build/cmake/clim_*_test`; run them directly (`ctest` fails to start in the box).
- There is no `Xvfb` in the box. To see the menu over the picture, the last stage built a throwaway program that
  includes `launcher.c` and saves offscreen screenshots.

## Pushing

`git push origin main`. If the submodule `disasm/ps2-retranslation` changed, push it first to the owner's fork
(`git -C disasm/ps2-retranslation push fork HEAD:climatrol`); its `main` tracks ExcalZ's repository, never push there.
Never push to `upstream`.

## State at the start

- Pushed: the music pack converter and archive support. The owner tested both and they work (device not recorded).
  A pack is added with **Add music from a file...** (zip, 7z, rar, wav) or **Add music from a folder...**.
- A build now needs `third_party/libarchive` and the liblzma headers (`docs/BUILDING.md`).
- No recorded test by the owner: saving the music choice, hours played, the Stats screen, location in save details.
- The APK and Switch builds are older than the music, Load and chest changes, and were not built with the archive work.
- `docs/images/00-launcher.png` and `00-launcher-settings.png` need retaking with the new art (the settings one also
  shows the old **Add music...** row). `03-field-menu.png` shows neither the Music nor the Load row;
  `10-dungeon-map.png` shows the old panel.
- The owner's saves and music under `~/.local/share/climatrol/` are theirs: only read, or work on a copy.

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs or music.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.

## When done

Check the launcher at several window shapes, retake the two launcher screenshots, rebuild the AppImage and say how to
test. Do not commit until the owner has tested it.
