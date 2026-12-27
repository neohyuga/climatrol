# Handoff, stage 21: release v0.4.0

Written 2026-12-26. Work in `~/Development/active-projects/climatrol/src` (the git repo).

**On hold** (2026-12-27): the items under "Asked for by the owner (2026-12-27)" in `TODO.md` come first.

## The task

Proposed, not asked for by the owner: **confirm it first.** The request list is built, and the last tag is `v0.3.0`,
about twenty commits back.

1. Check that `README.md`, `docs/FEATURES.md`, `docs/BUILDING.md` and `docs/TESTERS.md` match what is built.
2. Run the checks below from the commit to be tagged.
3. Tag `v0.4.0` (annotated, as the earlier tags are) and push the tag.
4. Rebuild the AppImage, APK and Switch builds, so the launcher shows the new version (it comes from git).

The project is source only: attach no builds to anything public.

## Decide with the owner first

- Whether this is the task.
- The version number, and whether they want a GitHub release with notes or only the tag (there was no release
  for `v0.3.0`).
- Whether ExcalZ or FlamePurge have replied. As of 2026-12-24 the owner was waiting; a reply may change the credits.
  Do not chase or send anything.

## State at the start

- Pushed: `b73a41e`. The owner tested the Android and Switch builds, including the map and touch on Android.
- Not committed: this file and the last test results in `TODO.md`.
- The owner's saves and music under `~/.local/share/climatrol/` are theirs: only read, or work on a copy.

## Build and check

The host is immutable: build the desktop port in the `grok-box` distrobox. Unit tests are `build/cmake/clim_*_test`;
run them directly. `cycle`, `map` and `save` need a ROM (and a save for two): give them copies.
`bash packaging/build-switch.sh` uses podman; `bash packaging/build-apk.sh path/to/SDL3-3.4.22` needs the Android
SDK, NDK and JDK 17, and signs with the key in `~/.climatrol-keys/` (keep it).

## Rules

- No ROM, patched ROM, save, extracted game data, music or generated C in any commit. Do not download ROMs or music.
- Commit only when the owner asks. Ask before anything public, including tags and releases.
- If the submodule `disasm/ps2-retranslation` changed, push it first to the owner's fork
  (`git -C disasm/ps2-retranslation push fork HEAD:climatrol`). Never push to its `main` or to `upstream`.
- Commit author stays the GitHub no-reply address already configured.

## When done

Say what was tagged and pushed, where each build is, and what was not tested.
