# Handoff: PSIIRecomp stages 3–4 (Claude Code)

## Where things stand

The project is a static recomp of **Phantasy Star II** (Genesis, US Rev A) built on a fork of **PSIVRecomp** (MotaviaWorks, GPL-3). Read these first, in this order:

1. `handoff.md`: the original plan, rules and stage list.
2. `HANDOFF-REPORT.md`: what Grok Build did in stages 1–2, plus a detailed inventory of the PSIV-specific code still in the fork. **That inventory is the map for this stage.**

**Status at commit `2c9b68d`** (local only, on `src/` branch `main`):

- `python tools/build_disasm.py` rebuilds a ROM byte-identical to Rev A:
  - SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231`
  - 786,432 bytes, CRC32 `904FA047`
- The listing is written to `build/disasm/ps2.lst`: 86,387 lines with bytes and 7,249 labels.
- `game.toml` and `tools/game.py` hold the game config. `prepare_rom.py` and `build_disasm.py` use them.
- The disassembly is the `disasm/ps2-retranslation` submodule (ExcalZ, pinned at tag v1.0.6). It is built from a copy under `build/`, with every option at 0 and US text restored.
- **Location:** the repo lives at `psii-recomp/src`, not `~/Games/PhantasyStarII`. Work wherever it currently is. Don't move it yourself.

## Your scope

- **Stage 3:** make the 68000 decoder check pass against every PSII instruction.
- **Stage 4:** run the resolver to build the function map and indirect-jump targets, and account for every indirect jump.
- **Plus prep for stage 5:** find the PSII counterparts of PSIV's hooks. Report them; don't implement them.

**Out of scope:** `emit.py` hooks, `runtime/` and `CMakeLists.txt`. Don't change these, except for the smallest edit needed to keep a tool from crashing on import. Stop when the "Done when" list passes, then write the report.

## Environment

- **Host:** Bazzite (immutable). **Never use `rpm-ostree`.**
- **Container:** the existing Arch distrobox `grok-box` already has git, gcc, make, Wine and Python 3.14. Run build commands through it, e.g. `distrobox enter grok-box -- python tools/build_disasm.py`. If something is missing, install it inside the container.
- **Assembler:** the only one that reproduces the ROM is `PSII_Disasm/AS/win32/asw.exe` (Macro Assembler AS 1.42 build 89) under Wine, with `AS_MSGPATH` pointing at `AS/win32`. Flamewing `asl` build 212 misplaces the Z80 PCM block by 158 bytes, at `PCMDrums`.
- **Git identity:** commit as `neohyuga <4462186+neohyuga@users.noreply.github.com>`.

## Rules (carried over)

- **No game data in git.** That means no ROM, no assets and no generated C.
  - Files under `analysis/` may hold addresses, labels and classifications, but never raw ROM bytes or data dumps.
  - Before each commit, check the largest tracked files: `git ls-tree -r -l HEAD | sort -k4 -n | tail -5`. Anything near 786,432 bytes is a red flag.
  - Note that the ROM extension `.md` is also the markdown extension.
- **Ask before anything public.** No pushes, PRs or upstream issues without the owner's OK.
- **Never edit the disassembly's game code.** It's pinned in a submodule. Fixes belong in tools or in data files.
- **Manual fixes go in data files.** Hand-resolved jump targets go in a reviewable data file, not in code. Use something like `analysis/manual_targets.toml`, and give each entry a comment with the listing address and label it came from.
- **The parent folder holds ROM zips and lory90's loose ROM-dump `.bin` files.** Never `git init` there or reference those files from the repo.

## Steps

### 0. Check the starting point

- Rebuild from clean and confirm the SHA-1 line.
- Run the largest-file check above on `2c9b68d`.
- Read the PSIVRecomp tools named below end to end before changing them.

### 1. Make the version layer read `game.toml`

`tools/version.py` is still PSIV's cartridge table:

- `PSIV_VERSION` selects us, jp or rt.
- Paths are `rom/psiv.bin` and `ps4.lst`.
- Function prefixes are `F`, `J` and `R`.
- C table names are `psiv_functions_*`.

`program.py`, `resolve.py` and `emit.py` all import it. Replace its PSIV constants with values loaded from `game.toml`:

- ROM path, listing path and analysis directory
- function prefix and C table name (e.g. `psii_functions_us`)
- ROM size

Keep the module's public names where that's cheaper than touching every caller. PSIV support can be dropped, since this fork is PSII-only. **Leave `emit.py` hooks alone.** If importing `emit.py` breaks, a minimal fix is fine.

### 2. Stage 3: the decoder check

`tools/validate_decoder.py` hard-codes three things:

- **Paths:** `disasm/ps4disasm`, `ps4.lst` and `rom/psiv.bin`. Make them come from config.
- **The `p2bin` window:** it's `$0-$2FFFFF` (3 MB). Use the PSII ROM size instead: `$0-$BFFFF`.
- **The assembler:** it uses `asl` on Linux.

Try `asl` first. The decoder reassembles 68000 instructions, and the `asl` mismatch is in Z80 section layout, so `asl` may be fine here. If differences turn out to come from the assembler rather than the decoder, switch the check to `asw.exe` under Wine with the same flags as the build. Write down which you used and why.

Understand the existing `0(an)` displacement workaround before you keep or drop it. It exists because `asl` rewrites a zero displacement.

**Things to exclude:**

- The Z80 PCM drum block is under `listing off`, so it isn't in the listing at all.
- The rest of the sound driver is `dc.b` data on the 68000 side.
- Only instructions the listing marks as 68000 code should be checked. If data shows up as decoded code, fix the classification. Don't loosen the check.

**Target:** zero mismatches. Each residual exception needs an explanation in the report.

### 3. Find PSII's entry points and vectors

`program.py` assumes PSIV's RAM trampoline: the HInt vector at `$FFECB0` (`HInt_Jump`), with its target written at vector+2.

- Read the PSII vector table and startup code in the disassembly.
- Find the real entry points: reset, VInt, HInt, traps, and any RAM-resident jump stubs.
- Put them in config. Don't assume PSIV's addresses carry over.

### 4. Stage 4: the resolver

Run `tools/resolve.py` to produce `analysis/functions.json` and `indirect_targets.{json,md}`. Then account for every indirect control-transfer site: `jmp`/`jsr` through a register, a PC-relative index or memory, plus `rts`/`rte` tricks. Expected patterns:

- **PC-relative jump tables:** `jmp tbl(pc,d0.w)`, or `move.w tbl(pc,d0.w),d0` followed by `jmp tbl(pc,d0.w)`.
- **Longword pointer tables:** `movea.l tbl(pc,d0.w),a0` followed by `jmp (a0)`.
- **Routine pointers stored in RAM:** object/state routines, menu handlers, battle and field state machines.
- **Traps and RAM vectors** found in step 3.

Classify each site as one of:

- **`static`:** the tracer resolved it.
- **`table`:** resolved from a jump table whose bounds you checked.
- **`manual`:** an entry in the data file, with its evidence.
- **`dynamic`:** genuinely runtime-only. Say why, and what the runtime fallback will need.

The tracer may not know where a table ends. Use the disassembly's labels and the index range to set bounds, and record how you decided. Use PSIV's handling and `docs/PLAN.md` as precedent.

**Coverage:** report the share of 68000 code bytes in the listing that the function map reaches. List every code label it doesn't reach, and give each one a reason: dead code, a data label, or a missed indirect target.

**Optional, only if cheap:** confirm targets against an execution trace from an emulator with a 68000 trace logger, run on the owner's ROM locally. Keep the traces out of git. Skip this if it needs much setup; stage 5 can use the runtime for it instead.

### 5. Prep for stage 5 (report only)

Map each PSIV hook in `emit.py` to its likely PSII counterpart: label, address, and first instruction from `ps2.lst`. The hooks are:

- `WaitForVInt`, which is essential
- `UpdateSound`, which is essential
- `FieldObj_Move` and field-step begin
- the save-page and SRAM transfer routines (`TransferToSRAM` and its relatives)
- battle formation
- the sprite-attribute widescreen sites

Where PSII has no equivalent, say so. **Don't edit `emit.py`.** Also record:

- PSII's save format: the SRAM window, any signature string, and the slot layout.
- The stock text overflow at `loc_2019E`: a message expands to 1,056 bytes into a 704-byte `text_buffer`. Note which RAM it overwrites, since the runtime must reproduce that exactly.

### 6. Verify and commit

- Run the full pipeline twice from clean: `prepare_rom` → `build_disasm` → `validate_decoder` → `resolve`.
- Confirm the outputs are identical between the two runs.
- Make small local commits with clear messages.

## Done when

- [ ] `validate_decoder.py` passes with zero unexplained mismatches against `ps2.lst` and the Rev A ROM.
- [ ] `version.py` and the other stage-3/4 tools get every game-specific value from `game.toml`. No PSIV paths, sizes or names remain in that path.
- [ ] `resolve.py` produces `analysis/` output for PSII, and every indirect site is classified. Nothing is left `unknown`, and every `dynamic` site has a reason.
- [ ] Coverage numbers and the list of unreached code labels are in the report.
- [ ] The four-step pipeline is reproducible from clean and documented as commands in `README.md`.
- [ ] No game data is tracked, per the largest-file check. Nothing has been pushed.

## When you're done

Write `HANDOFF-REPORT-stage3.md` next to `HANDOFF-REPORT.md`. Include:

1. What changed, file by file, and why.
2. Decoder results: which assembler you used and why, and the exceptions with their explanations.
3. PSII entry points and vectors.
4. The indirect-site table: address, label, pattern, class, and targets or reason.
5. Coverage and unreached labels.
6. The hook-mapping table, plus the save-format and `loc_2019E` notes.
7. Open questions and risks for stage 5 (emit and runtime).
