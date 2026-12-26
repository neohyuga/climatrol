# Handoff, stage 20: bring the APK and Switch builds up to date

Written 2026-12-26. Work in `~/Development/active-projects/climatrol/src` (the git repo).

## The task

Proposed from what is left over, not asked for by the owner: **confirm it first.** The list of 2026-12-25 and the new
launcher art are built.

1. Build the APK and the Switch `.nro` with everything since their last builds.
2. Retake the two old screenshots: `docs/images/03-field-menu.png` (no Music or Load row) and `10-dungeon-map.png`
   (the older, narrower panel).

## Decide with the owner first

- Whether this is the task, or something else from `TODO.md`.
- Which builds: APK, Switch or both, and which device each will be tested on.
- The music converter and archive support are in the AppImage only, as the owner chose. Keep it so unless they say
  otherwise, and check that the other builds still compile and show no dead rows.

## What is already known

- `bash packaging/build-switch.sh` uses podman and needs `build/gen-rt` and `build/delta-rt`.
- `bash packaging/build-apk.sh path/to/SDL3-3.4.22` needs the Android SDK, NDK and JDK 17. It signs with the key in
  `~/.climatrol-keys/`; keep that key, or the APK will not install over the old one.
- The APK build rewrites the five committed `android/res/mipmap-*/ic_launcher.png` from `packaging/climatrol.png`.
  They still hold the old icon, so expect them as changes, check them and include them when committing.
- The Switch icon is `packaging/climatrol.jpg`, already the new one.
- The art is computed when the launcher opens and when the window changes size, and now does more work for each
  pixel. **Not measured** on the Switch or a phone: ask the owner to watch for a pause.
- The redrawn launcher has not been run on the Switch or Android.
- Untried there too: the chest list on the map (gamepad, touch), Load and Music in the field menu.

## Build and check

The host is immutable: build the desktop port in the `grok-box` distrobox. Unit tests are `build/cmake/clim_*_test`;
run them directly. `cycle`, `map` and `save` need a ROM (and a save for two): give them copies.

## Pushing

`git push origin main`. If the submodule `disasm/ps2-retranslation` changed, push it first to the owner's fork
(`git -C disasm/ps2-retranslation push fork HEAD:climatrol`). Never push to its `main` or to `upstream`.

## State at the start

- Pushed: `183e4bb`, the launcher's art. The owner tested the AppImage and approved it (device not recorded).
- No recorded test by the owner: saving the music choice, hours played, the Stats screen, location in save details.
- The owner's saves and music under `~/.local/share/climatrol/` are theirs: only read, or work on a copy.

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs or music.
- Commit only when the owner asks. Ask before anything public.
- Commit author stays the GitHub no-reply address already configured.

## When done

Say where each build is and how to install and test it. Do not commit until the owner has tested.
