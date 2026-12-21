# Handoff: PSIIRecomp stage 9 (launcher, widescreen, cheats; for Grok Build)

## Where things stand

The PSII port runs on Linux (SDL3 player, local AppImage) and has a side-loadable Android arm64 APK (stage 8). Read first: `handoff-stage6.md` (build commands, rules, layout), `HANDOFF-REPORT-stage7.md`, `HANDOFF-REPORT-stage8.md`. Stage 8's APK has **not yet been run on a device**; if the owner reports a bug in it (audio, touch, picker, pacing), that comes first and overrides this handoff.

The repo is `psii-recomp/src` (git, branch `main`, local commits only). **Never `git init` the parent folder, and never reference the loose ROM and `ps2disasm/` files there.**

Owner decisions so far:

- **Local only.** No pushes, no releases, no uploads. The APK and AppImage stay on this machine.
- **Deleting `runtime/` and the PSIV tools is deferred** to a clean-up stage. Do not delete anything. `runtime/` stays as a **reference only**: read it, do not link or copy PSIV branding from it.
- `psii_headless` stays `--sram`-only. Adding a new flag to it is fine (see Cheats); changing the save behaviour is not.

## Goal

A launcher screen for the PSII player, like the one the PSIV port has, with:

1. **Start game** and **Quit**, plus a **Settings** page.
2. **Widescreen** selection (off, 16:9, and 21:9 if it turns out cheap).
3. **ROM** selection and **save folder** selection.
4. A **Cheats** page with **EXP multiplier** and **MST (meseta) multiplier**, each **1x, 2x, 3x, 4x, 8x**.

It works on desktop (keyboard and gamepad) and on Android (touch, and a gamepad), and everything is remembered in `config.ini`.

## Reference (read, do not link)

- PSIV's launcher: `launcher()` and the menu code in `runtime/main_sdl.c` (12k lines; read only the launcher, settings page, and `settings` table parts), `runtime/uikit.c`, `runtime/touch.c`.
- PSIV's cheats: `runtime/cheats.c` and `cheats.h` (RAM edits between frames, never on the game's code). The header comment is a good model.
- PSIV widescreen: `runtime/widemap.c`, README section "16:9 widescreen".
- Fonts: `res/fonts/` has Noto Sans and Noto Sans Bold (OFL), committed with their licence. The APK did not include them; the launcher needs a font, so decide how to ship it (see Rules).

## Rules specific to this stage

- Do not edit `tools/emit.py`, `tools/resolve.py`, `tools/m68k.py`, `analysis/`, `psii/m68k.c`, the sound code, or the generated code. `psii/vdp.c` may be edited **only** for widescreen, in small steps, and only after the feasibility check in part 2; the stage 7 and 8 tests, the 40,000-frame fuzz, and a screenshot comparison of the unmodified 320 wide path (byte-identical PPMs with widescreen off, before and after) must stay green.
- The game must behave identically with every option at its default: widescreen off, multipliers 1x. Prove it with a headless run before and after (same seed, same frame count, identical final RAM hash or screenshots).
- **No game data in git** (ROM, saves, generated C, screenshots, captures). **No PSIV branding or art** (the MotaviaWorks mark, the launcher logo, Sega or Phantasy Star artwork). The launcher's look is original: plain shapes, the existing `packaging/psii-recomp.png` motif, Noto text.
- The launcher and settings code must be testable without a display where it can be: keep the settings model (`launcher_cfg` load/save, option lists, validation) separate from drawing, with a headless test like `psii_wincfg_test`.
- Everything runs in `grok-box`. Never `rpm-ostree`. Commit as `neohyuga <4462186+neohyuga@users.noreply.github.com>`, one commit per numbered step below, tested before the next. No owner email in files or commits.
- Licences: list anything new that ships (and its licence) in `README.md`. Noto Sans is OFL; if the APK or AppImage now bundles it, include its licence text the same way stage 8 included the others.

## Scope, in order

### 1. Settings model and `config.ini`

Extend `psii/wincfg.c` (or a new `psii/settings.c` that wincfg uses; keep wincfg's existing keys and tests working):

- New keys, all optional, junk means default, no error output (the stage 7 rule): `widescreen` (`off`, `16:9`, `21:9`; default `off`), `rom_path` (a path, default empty: the data/files directory's `psii.bin`), `save_dir` (default empty: the XDG data directory, or the app files directory on Android), `exp_mult` and `mst_mult` (one of 1, 2, 3, 4, 8; default 1; any other value means 1).
- `psii/userdir.c`: resolve the save and ROM locations through the settings. Command-line arguments still win (a ROM argument, the second save argument). The one-time copy of an old `<rom>.sram` and the atomic writer stay as they are.
- **Changing the save folder never moves or deletes the old save.** If the new folder has no `psii.sram` and the old one does, offer a copy in the launcher (a Yes/No), never silent. State clearly in the UI which file will be used.
- **Android:** the save folder is the app's private files directory and cannot be chosen (scoped storage). Show the path read-only there, and offer "Copy save to a folder" through `SDL_ShowSaveFileDialog` only if it is cheap; otherwise skip it and say so in the report (the owner can `adb run-as`).
- Check: a headless test with a temporary config dir (defaults, junk, round trip, each multiplier, an invalid multiplier, an old `config.ini` with only the stage 7 and 8 keys still loads).

### 2. Widescreen feasibility, then the option

PSIV drew widescreen margins using its own map reader (`widemap.c`) because the game only fills a 320-pixel view of the planes. **That reader is PSIV-specific and will not work for PSII.** What already exists in `psii/`: `VDP_MAX_W` is 576, `vdp.h` has `vdp_view_x0`/`vdp_view_w`, `vdp_margin_entry`, `vdp_plane_xy`, and `platform_frame(px, w, h)` takes a width, so the plumbing is mostly there; verify what actually works in `psii/vdp.c` (the file is 493 lines, much smaller than PSIV's).

Do a **short feasibility pass first and report it before building the full thing**:

1. Make the frame wider with margins filled from the planes as they stand (the plain way) and take screenshots in: the overworld/field (Paseo, Motavia fields), a town, a dungeon, the title, a battle, the menus. Say what is stale, repeated, or garbage at the edges.
2. Decide per screen: **field/town/dungeon** may get wide margins; **title, battle, menus, cutscenes, text boxes** stay 320 wide, centred, with a black or backdrop-coloured border. (PSII's battle and menu screens are laid out for 320.) The decision must be made by the game's state (which screen is running), not by guessing pixels; find the game-state RAM the disassembly uses (`game_screen`, `ScreenID_*` in `ps2.constants.asm`).
3. For the field, work out whether the map data in RAM (the level's block map and the plane scroll) is enough to draw true margins, the way `widemap.c` does. If it is, build it as a small `psii/widemap.c`. If it is not cheap, ship only (a) the wider window with the picture centred and black margins (still useful: it is the "pillarbox" option) and (b) margins from the plane contents with an honest note, and **say plainly in the report what is not solved**.

Option behaviour: `off` keeps 320×224, exactly as today. `16:9` draws 400 px wide in the screens that allow it (224 × 16/9 ≈ 398; use 400), `21:9` 532 px if you get that far. The choice only changes the logical frame width; sprite culling, scroll and everything the game does stay the same. Touch controls and the letterbox math (`psii/touch.c`, the safe-area code in `platform_sdl.c`) must use the frame's real width.

**The owner's gate:** if true field margins turn out to need more than about a day of careful work or touch `m68k.c`, stop after the pillarbox version, write down what you found, and ask. Do not fake it.

### 3. The launcher

New `psii/launcher.c` and `launcher.h`, drawn with SDL in the same window as the game, run before the game boots:

- **Pages:** Main (Start game, Settings, Quit), Settings with sub-pages Game (ROM, Save folder), Display (Widescreen, Integer scale, Fullscreen on desktop, Touch opacity on Android and touchscreens), Cheats, About (version string, licences, where the files are).
- **Start game** is disabled, with a one-line reason, until a valid ROM is chosen (size 786,432 and `psii_load` accepts it; reuse the stage 7 check and message about the byte-identical rebuild, SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231`).
- **ROM selection:** a "Choose ROM" action that opens `SDL_ShowOpenFileDialog` on desktop and Android, validates, and (Android) copies into the files directory as stage 8 does, (desktop) stores the chosen path in `rom_path` and does **not** copy it. A bad file shows the message and keeps the old choice. The old no-ROM window and picker path from stages 7 and 8 become "the launcher opens on Settings > Game with the message".
- **Save folder (desktop):** "Choose folder" with `SDL_ShowOpenFolderDialog`, then the copy offer from part 1. Show the full current path.
- **Input:** keyboard (arrows, Enter/C = confirm, Esc/B = back, as in the game), gamepad (same mapping as the game: south = B/back, east = C/confirm), touch (tap rows, big enough targets, a Back button; scroll if the list is longer than the screen). Rows are one set of widgets used by all three.
- **Layout** must work in landscape on a phone (about 2 : 1), at 320×224 scaled up, and in a resized desktop window; text from Noto, readable at a 960×672 window and on a phone. Respect the display safe area (stage 8).
- **When it shows:** `psii` with no ROM argument opens the launcher. `psii ROM [SAVE]` goes straight to the game, as the stage 7 tests, the AppImage smoke test, and the soak scripts use it; add `--launcher` to force the launcher even with a ROM argument and `--play` to skip it when a valid ROM is already configured. `--help` documents all three. On Android it always opens the launcher; Start game is the first row and focused.
- **Getting back:** from the game, a way to return to the launcher, with the game's save written first: Esc on desktop currently quits; keep Esc = quit, and add **F10** (desktop), a gamepad **Start + Select-less chord** of your choice (say what it is: e.g. hold Start for 1.5 s) and, on Android, **Back** keeps its stage 8 meaning (save and background), plus a small touch "menu" button in a corner of the touch overlay. Returning must write the SRAM, stop the audio, free the cartridge state, and allow Start game again without leaking or crashing (test: start, return, start, return, ten times, in the headless harness where possible and by a scripted SDL dummy-driver run).
- **Quality bar:** this is a front door, keep it small and clear. No animations or music needed. If you reuse PSIV's layout ideas, rewrite them; do not copy PSIV assets.

### 4. Cheats: EXP and MST multipliers

A new `psii/cheats.c` and `cheats.h` (PSII's, not `runtime/cheats.c`). **RAM edits only, never the game's code.** Facts from the disassembly (`disasm/ps2-retranslation/PSII_Disasm/ps2.asm`, around `loc_F27E` to `loc_F308`, the end of battle; verify against `build/disasm/ps2.lst` and the generated map):

- `enemy_data_buffer` is `$FFFFCB00`. The battle's total EXP is the long at `enemy_data_buffer+$30` (`$FFFFCB30`), and its total meseta is the long at `+$34` (`$FFFFCB34`).
- `loc_F27E` reads the EXP, divides it by the number of living characters (adding 1), stores it in `exp_points_buffer` (`$FFFFDE6A`), adds it to each living character's long at `+$C` of their `character_data_buffer` entry (`$FFFFC000`, `$40` bytes a character), clamped at 9,999,999.
- `loc_F308` then adds the meseta at `+$34` straight into `money_owned` (`$FFFFC620`) with `add.l`, **no cap**, and shows the same value in the victory message through `meseta_value` (`$FFFFDE6A`, shared with the EXP buffer).
- Level-ups are checked afterwards from the new EXP (`loc_F328`, `Character_ProcessLevelUp`).

Design (decide it, justify it in the report): the cleanest approach is to **multiply the two battle totals once per battle**, before the game's reward routine reads them, so the game's own message, split among the living, level-up and caps all behave as if the enemies had been worth more. That needs a reliable "the battle is won and the reward routine is about to run" signal read from RAM between frames (`event_routine` at `$FFFFDE58` and the battle state; find which `event_routine` value `loc_F27E` and `loc_F308` are, and make the multiply happen **once** per battle: remember that you did it, and clear that when `enemy_data_buffer` is rebuilt for the next fight or the screen changes). The alternative is the PSIV way (add the gain again after the fact); say why you did or did not choose it. Edge cases to cover and test or explain:

- The Neifirst boss battle (`enemy_data_buffer == $100`) takes a different path at `loc_F24E`; check it still works and does not multiply twice.
- Fleeing, losing, and the game-over path must award nothing and multiply nothing.
- **Clamp the meseta result** (the game's cap is 99,999,999 in `AddToMoneyOwned`, but the battle path does not apply it; do not let a multiplier overflow the long or exceed the cap) and EXP (`$98967F`).
- 3x and 8x must be exact integers (multiply, do not scale by float).
- Save states and the rewind or autosave logic (if any are in `psii/`) must not hold a half-multiplied state.
- The cheat applies to the SDL player and, for testing, `psii_headless`: add `--cheat exp=N` and `--cheat mst=N` there (N in 1, 2, 3, 4, 8). Do not change `--sram`.

Settings page: **Cheats** with two rows, `EXP multiplier` and `MST multiplier`, each cycling `1x 2x 3x 4x 8x`, and a line saying cheats never touch the save file's rules beyond the values won, and that **a save made while a cheat is on is a normal save** (nothing is marked). Persist as `exp_mult` and `mst_mult`.

Check (deterministic): use `psii_headless` with the stage 6 button script and `--fuzz` seeds from a **copy** of the save, log each battle's reward, and show that with `exp=4` the first battle's EXP and meseta are exactly 4x the 1x run's for the same seed and frames up to that battle. Show both numbers in the report. Also run with every multiplier (1, 2, 3, 4, 8) and confirm no `FATAL` and no overflow past the caps. Say plainly if you could not reach a battle win in the harness, and what you did instead (for example, setting the battle RAM by a test hook).

### 5. Android integration and packaging

- The launcher must work in the APK: touch rows, the picker for the ROM, Android Back = save and background (not "back out of the launcher", unless a sub-page is open, then it goes up one level).
- `packaging/build-apk.sh` must include whatever new assets the launcher needs (the font and its licence) and keep the APK free of the ROM and generated C. Update the AppImage script likewise.
- Bump nothing that needs the owner's key to change: the APK still signs with `~/.psii-keys/psii.jks`.
- If a device or emulator is reachable by `adb`, install and run, screenshot the launcher and a game frame, and read `logcat`. If not, **say plainly the APK was not run**.

### 6. Documentation

README: a launcher section (pages, what each setting does, the keys, the command-line flags), the cheats and what they change, widescreen limits (what is wide and what is not), and where the files are. Keep the PSIV half of the README alone.

## Out of scope

- Deleting `runtime/` or PSIV tools; changing `psii_headless`'s save behaviour.
- Other cheats (HP, TP, no random battles, money, weak enemies): not yet, but write the cheat module so they can be added as rows later.
- Mods, translation, HD text, new music, side panels, enhanced battle UI.
- 32-bit ARM or x86 Android, any release or upload.
- Retranslation as a build option.

## Done when

- [ ] `config.ini` has the new keys with defaults; old files still load; the test passes.
- [ ] The launcher opens with no ROM argument (desktop) and always on Android; Start game, Settings (Game, Display, Cheats, About), Quit work with keyboard, gamepad and touch; returning from the game to the launcher works ten times in a row.
- [ ] ROM and save folder can be chosen; changing the save folder never moves or deletes a save; the copy is offered, not automatic.
- [ ] Widescreen: the feasibility findings are in the report; the option works at least as pillarbox/plane-margin for field screens, 320 centred for battle and menus, and `off` is byte-identical to before.
- [ ] EXP and MST multipliers (1, 2, 3, 4, 8) apply exactly once per won battle, are clamped, and are proved by a same-seed headless comparison.
- [ ] Defaults give a game identical to stage 8's (headless hash or screenshots), and the stage 6 checks pass: `python tools/build_disasm.py` says `OK: byte-identical`, `validate_decoder.py` 19,261/19,261, a 40,000-frame `--fuzz` from a copy of the save with no `FATAL`.
- [ ] The APK builds and contains no ROM or generated C; the report says whether it was run.
- [ ] Nothing game-related tracked, nothing pushed, nothing deleted.

## When you're done

Write `HANDOFF-REPORT-stage9.md` next to the other reports:

1. What changed, file by file, and why (commit table).
2. The launcher: pages, controls, flags, config keys, where everything is stored.
3. Widescreen: what you found per screen type, what is wide, what is not, and what is not solved.
4. Cheats: the hook point, how "once per battle" is guaranteed, the clamp, and the same-seed numbers.
5. Exactly what was tested and what was not (device, touch feel, real gamepad, real display).
6. Open questions for the owner.
