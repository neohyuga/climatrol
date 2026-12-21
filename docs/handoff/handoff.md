# Handoff: Phantasy Star II Recomp (PSIIRecomp) for Grok Build

## Goal

Build a native Linux port of **Phantasy Star II** (Sega Genesis, USA) by static recompilation. Model it on **PSIVRecomp**, which does the same for Phantasy Star IV.

**Your scope in this handoff is stages 1–2 only:**

1. Fork PSIVRecomp and swap in a Phantasy Star II disassembly.
2. Get the PSII disassembly to reassemble into a ROM that is **byte-identical** to the owner's USA cartridge dump, using PSIVRecomp's own build tooling. Adapt that tooling as needed.

Stop when stage 2 passes. Then write a report (see "When you're done"). Claude Code takes over from stage 3: the decoder check, the indirect-jump resolver, C emission and runtime debugging.

## Background

- **PSIVRecomp:** https://github.com/MotaviaWorks/PSIVRecomp
  - Its pipeline runs in this order:
    1. `tools/prepare_rom.py` checks the ROM's SHA-1.
    2. `tools/build_disasm.py` reassembles the disassembly and must match byte for byte.
    3. `tools/validate_decoder.py` checks the 68000 decoder.
    4. `tools/resolve.py` builds the function map and indirect-jump targets into `analysis/`.
    5. `tools/emit.py` writes C to `build/gen/`.
    6. CMake builds the executable.
  - The runtime (`runtime/`) contains the 68000 core, bus, VDP, sound (ymfm for the YM2612, floooh `z80.h`, a custom PSG) and SDL3 front ends.
  - The disassembly is a git submodule at `disasm/ps4disasm` (from squidfeatures/ps4disasm, originally by lory90). The tools are hard-wired to PSIV names such as `ps4.lst` and `ps4.constants.asm`.
- **Disassembly to use:** https://github.com/ExcalZ/ps2-retranslation
  - This is Excalibur_Z's Phantasy Star II retranslation. It's built as a source patch on lory90's PSII disassembly, which is vendored in the repo under `PSII_Disasm/`.
  - With every engine option set to 0 and every `en` text field equal to its `us` counterpart, it builds byte-identical to the **US release (Rev A)**. `python tools/checkstock.py` verifies this.
  - Use this repo instead of the older lory90 disassembly. A later stage can then offer the retranslation as a build option.
- **Other PSII disassemblies (reference only):** lory90's original is on romhacking.net (document 685) and at github.com/lory90/ps2disasm.
- **No existing PSII recomp was found** (checked Dec 2026). General Genesis recompilers such as mstan/segagenesisrecomp, sp00nznet/genrecomp, AnyGenesis and PixelSorcery have no PSII support.

## Environment

- **Host:** Bazzite (Fedora Atomic, immutable). **Do not layer packages with rpm-ostree.** Put build dependencies in a distrobox or toolbox container. Python tools can run on the host only if they need nothing beyond the standard library.
- **Project folder:** `~/Games/PhantasyStarII/`. Mirror the PSIV project layout:
  - `src/`: the fork, cloned here
  - `roms/`: the owner's ROM dump (**never commit it**)
  - `dist/`: build outputs
- The owner supplies the USA ROM and will put it in `roms/`. If it isn't there, stop and ask. Don't download a ROM from anywhere.
- **Git identity:** commit as `neohyuga` using the noreply address `4462186+neohyuga@users.noreply.github.com`. Pushes that would expose a real email address are blocked.

## Rules

- **No game data in the repo.** That means no ROM, no extracted graphics or audio, and no generated C. Check that `.gitignore` covers `rom/`, `roms/`, `build/` and `dist/` before the first commit.
- **Ask before anything public.** Don't push a public repo, open a PR, or file an issue upstream without the owner's OK. Local commits are fine.
- **Check licenses first.** Read PSIVRecomp's license and ExcalZ's `LICENSE` and `NOTICE.md` before forking. Record what you find in the report. If either one forbids what this plan needs, stop and report.
- **Don't alter the disassembly source to force a match.** If the rebuild doesn't match, find out why: assembler version, include paths, revision differences, padding or checksum. Changes to build tooling are fine. Changes to game code in the disassembly need a written justification.
- **Prefer generalizing over hard-coding.** Where a PSIVRecomp tool hard-codes PSIV paths or names, make the value configurable, for example a small per-game config such as `game.toml` or a Python dict. Don't just search-and-replace `ps4` with `ps2`.
- **Leave the runtime alone.** The VDP, sound and frame loop are out of scope for this handoff. Note PSIV-specific runtime hooks you notice, but don't change them.

## Step-by-step

1. **Survey.** Read PSIVRecomp's README, `docs/PLAN.md` and `tools/`. Then read ExcalZ's README, `tools/checkstock.py` and the build scripts.
   - Write down which assembler each project uses, and the exact version.
   - Write down how each project produces its listing file.
2. **Plan.** Use plan mode. Post the plan and wait for approval before changing anything.
3. **Set up.**
   - Clone PSIVRecomp into `~/Games/PhantasyStarII/src`.
   - Add ExcalZ's repo as a submodule, for example `disasm/ps2-retranslation`, pinned to a specific commit.
   - Remove or disable the PSIV disassembly submodule.
4. **Confirm the ROM.**
   - Hash the owner's dump: SHA-1 and CRC32.
   - Compare it with the revision that ExcalZ's build targets.
   - If the dump isn't US Rev A, stop and report.
5. **Reproduce ExcalZ's own stock build first.** Use its native tooling inside the container, with all options at 0, and confirm `checkstock.py` passes. This tells you the toolchain works before you touch PSIVRecomp's tools.
6. **Adapt PSIVRecomp's tooling.**
   - Make `tools/prepare_rom.py` and `tools/build_disasm.py` produce a byte-identical PSII ROM and the listing file that later stages need.
   - Keep the stock options pinned at 0 for this build.
7. **Verify.**
   - Run the rebuild twice from a clean state.
   - Confirm the SHA-1 matches the owner's ROM both times.
   - Confirm the listing file is produced.
8. **Commit** locally with clear messages.

## Done when

- [ ] One command, run from a clean checkout plus the owner's ROM, rebuilds the PSII ROM **byte-identical** to the owner's dump, and the SHA-1 is printed.
- [ ] A listing file comparable to PSIV's `ps4.lst` is generated, for use by the decoder and resolver stages.
- [ ] Game-specific values live in one config place, not scattered through the tools.
- [ ] Nothing copyrighted is committed. `git status` and `git log --stat` are clean of ROM and asset files.

## When you're done

Write `~/Games/PhantasyStarII/HANDOFF-REPORT.md` with these parts:

- What you changed, file by file, and why.
- The assembler and toolchain versions, and the container recipe.
- The ROM's revision and hashes. Never include ROM contents.
- License findings.
- Every PSIV-specific assumption you found in the later tools (`validate_decoder.py`, `resolve.py`, `emit.py`) and in `runtime/`. **List them; don't fix them.** This list is the main thing Claude Code needs.
- Open questions, and anything you weren't sure about.

## Later stages (not yours, for context)

3. Run the 68000 decoder check against every PSII instruction.
4. Resolve indirect-jump targets. PSII's jump tables are expected to take the most hand-fixing.
5. Emit C, adapt the runtime (remove PSIV-only enhancements, add battery-backed save RAM), and boot to the title screen.
6. Long playtests, then a Linux AppImage.
7. Extras: the retranslation as a build flag, and a meseta/EXP multiplier cheat.
