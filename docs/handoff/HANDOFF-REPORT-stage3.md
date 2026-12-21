# PSII recomp, stages 3–4

Local commits on `src/` (`main`), author `neohyuga <4462186+neohyuga@users.noreply.github.com>`. Nothing was pushed.

## Result

| | |
|---|---|
| Rebuild | byte-identical, SHA-1 `0711080e968490a6b8c5fafbb9db3e62ba597231` (checked at the start and twice more from a deleted `build/` and `rom/`) |
| Decoder check | 19,261 / 19,261 68000 instructions pass decode, length, mnemonic and byte round trip. Zero exceptions. |
| Indirect sites | 121 found (matches a grep of every non-direct `jmp`/`jsr` in the listing): 118 `table`, 3 `manual`, 0 `static`, 0 `dynamic`, 0 `unknown` |
| Coverage | 99.90% of 68000 code bytes reached from the vectors (69,504 of 69,574), 100% in the function map (694 functions) |
| Reproducibility | prepare_rom → build_disasm → validate_decoder → resolve run twice from clean. Every `analysis/` file has the same SHA-1 both times. `ps2.lst` differs only in the assembler's timestamps (page headers and the `*TIME` symbol). |
| Largest tracked files | `functions.json` 110 KB, `indirect_targets.json` 116 KB (PSIV's copies were 799 KB and 653 KB). Nothing near 786,432 bytes. No ROM bytes in `analysis/`: only addresses, labels, and instruction text. |

## 1. What changed

| File | Change |
|---|---|
| `tools/version.py` | Rewritten. No PSIV constants, no `PSIV_VERSION`. Reads `game.toml` through `game.py` and keeps the public names (`ROOT`, `V`, `ROM`, `LST`, `ANALYSIS`, `GEN`, `PREFIX`, `TABLE`) so `program.py`, `resolve.py` and `emit.py` import unchanged. `import emit` still works; `emit.py` is untouched. |
| `game.toml` | Added `analysis`, `gen`, `function_prefix`, `function_table` (`psii_functions_us`), `decoder_work`. |
| `tools/listing.py` | **Parser bug fix.** A line with a label *and* an instruction (`PtrScreen_Sega:\t jmp (SegaScreen).l`) dropped both the label and the instruction. PSIV's source never did this, PSII's jump tables do it on every entry. The fix changes the counts: 86,387 → 86,598 listed lines, 7,249 → 7,460 labels, 19,189 → 19,261 68000 instructions. The earlier "8 length mismatches" came from this. |
| `tools/validate_decoder.py` | Paths from config. `p2bin` window from the ROM size (`$0-$BFFFF`). `--asm asw` (default) or `--asm asl`. |
| `tools/resolve.py` | PSII table handling (below), `analysis/manual_targets.toml` loader, per-site class, coverage section, a full site table in the `.md`. |
| `tools/program.py` | Comments only (listing name, "PSII has no RAM vectors"). |
| `analysis/manual_targets.toml` | New. Three entries, each with its listing address, label and evidence. |
| `analysis/*.json`, `*.md` | Regenerated for PSII. They replace PSIV's tracked copies. |
| `README.md` | The four-step pipeline as commands. |

### Resolver changes (why PSIV's logic was not enough)

1. **Table bounds.** PSIV ends a `bra`-table at the next label. PSII labels every entry (`PtrObj_…`, `PtrScreen_…`), so every table came out one entry long. A table is now the unbroken run of `bra`/`jmp`/`rts` entries (all short or all long), with `nop` padding allowed after an entry (the 8-byte `jmp (abs).l` + `nop` slots in `GameScreenTable`).
2. **`Table-4(pc,d1.w)`.** Event routines use a 1-based index, so the operand is `Table-4` and the first slot is the jump itself or the middle of an unrelated instruction. The table start is now `T + N`, read from the `-N(pc` in the listing text. Before this, 26 sites resolved to nothing or included the site itself as a target.
3. **Index mask.** Where `andi.w #M, dN` precedes the jump, only entries within `T..T+M` are kept. This is the bounds evidence for 50 of the 118 table sites. In every case the run ends at real code before the mask limit (the masks are power-of-two roundings: `$1C` for 4–7 entries, `$3C` for 8–15, and so on), so the mask never had to cut a table. The other 68 sites have no mask and rely on the run alone: 62 are 1–8 entry per-object state tables, `GameScreenTable` (7 entries), and the 5 sound-driver tables (`cfJumpTable` has 32 entries, exactly the `$E0`–`$FF` command range). In all 118 cases the instruction after the run is not a branch.
4. **Manual file.** `analysis/manual_targets.toml`, keyed by site address.

### Manual sites

| Site | Label | Why the tracer could not do it |
|---|---|---|
| `$326` `jsr (a1,d0.w)` | `RunObject` | `a1 = ObjectTable-4` and ids start at 1. The table is `ObjectTable` (`$682`), 69 `bra.w` entries (ids `$01`–`$45`), ending at `loc_796`. |
| `$2600` `jmp (a2,d0.w)` | `loc_25FA` | `a2` is `ItemUsedIndex-$38` or `-$5C` (two `lea`s at `$2588`/`$2594`, both branch here). Targets are the 14 `bra.w` entries of `ItemUsedIndex` (`$2604`–`$2638`). |
| `$6136` `jmp (a3)` | `NemDec_Run` | `a3` is one of `NemDec_WriteAndStay` (`$616E`), `_XOR` (`$6178`), `NemDec_WriteAndAdvance` (`$6184`), `_XOR` (`$618E`). The tracer found two. The other two are entered only from the RAM variant at `$60BE`, which the source marks "doesn't seem to be used". |

## 2. Decoder results

**Assembler used: `asw.exe` (AS 1.42 build 89) under Wine, the default.** It is the assembler that built the ROM and the listing, it ships in the submodule, and nothing extra has to be installed. **`asl` build 212 gives the same result** (19,261/19,261, zero failures), so the stage-1 `asl` mismatch is confined to Z80 section layout, as the handoff suspected. Both are runnable (`--asm asl`). `asl` needs `p2bin` on `PATH`; without it the script falls back to the vendored `p2bin.exe` under Wine, which reads the same `.p` container.

The `0(an)` workaround is **kept**. It is needed for `asl`, which rewrites `0(a4)` as `(a4)`. `asw` keeps the displacement and the patch is then a no-op, but the macro in the source relies on the same behaviour (see `listing.py`), so the code path is unchanged.

Scope check: only lines the listing marks as 68000 and not `dc`/`ds`/`dcb` are checked. The listing has 0 Z80 lines (the PCM block is under `listing off`). No data decoded as code, so no classification changed. Mnemonics, lengths and bytes all match.

**Exceptions: none.**

## 3. Entry points and vectors

All 64 vectors are in ROM. **There are no RAM trampolines, no trap handlers, and no `trap` instructions.**

| Vector | Address | Label |
|---|---|---|
| 0 (stack) | `$FFFE00` | `system_stack` |
| 1 reset | `$206` | `EntryPoint` |
| 28 (level 4, HInt) | `$5C6A` | `HBlank`: a bare `rte` |
| 30 (level 6, VInt) | `$5A90` | `VBlank` |
| everything else (2–27, 29, 31–63, including all 16 traps) | `$200` | `ErrorTrap`: three `nop`s that run into `EntryPoint` |

- `program.py` already handles this: `ram_vectors()` returns empty, and `trap` is never executed. Nothing to put in config.
- `ErrorTrap` falls through into `EntryPoint`, so an unexpected exception restarts the game. The runtime should reproduce that, not halt.
- `EntryPoint` sets up TMSS, tests the checksum (`$232`–`$2E6`, `ChecksumError` loops forever at `$302`), then `GameInit`. The main loop is `MainGameLoop`: `jsr GameScreenTable(pc,d0.w)` (`$2A8`, 7 screens), then `bra.s MainGameLoop`.
- The VBlank handler runs a sub-routine table (`VBlankIndexTable`, selected by `vblank_routine` = `$FFFFF62A`), then `SoundDriverInput`, then `GenerateRandomNumber`, and clears `vblank_routine`.

## 4. Indirect sites

The full 121-row table (address, enclosing label, instruction, pattern, class, target span, bounds evidence) is generated at `analysis/indirect_targets.md`; machine-readable in `indirect_targets.json`. Summary:

| Group | Sites | Pattern | Class | Bound |
|---|---|---|---|---|
| Main loop (`$2A8`) | 1 | `jsr T(pc,d0.w)` → `jmp (abs).l` slots | table | run: 7 screens |
| Object routines (`$326`) | 1 | `jsr (a1,d0.w)` | manual | 69 entries |
| Object state tables (`$14F4`, `$15DC`, …, `$5A00`) | ~62 | `jsr T(pc,d0.w)`, 1–8 entries each | table | run |
| VBlank (`$5AF4`) | 1 | `jsr VBlankIndexTable-4(pc,d0.w)` | table | mask `$3C`, 9 entries |
| Screen event routines: menu (`$9A2A`…`$AAC2`), buildings (`$AF24`…`$CEEE`), intro (`$D164`…), A-button (`$D86E`, `$D8A2`, `$E998`), battle (`$EB18`…`$F44C`) | ~40 | `jmp T(pc,dN.w)` after `andi.w #M` | table | mask |
| Window prep (`$F5DC`) | 1 | `jsr T(pc,d0.w)`, 117 entries | table | mask `$3FC` |
| Item use (`$2600`) | 1 | `jmp (a2,d0.w)` | manual | 14 entries |
| Enemy techniques (`$2C9E`), battle command (`$1FE6`) | 2 | `jmp T-8(pc,d6.w)` etc. | table | mask |
| Nemesis writer (`$6136`) | 1 | `jmp (a3)` | manual | 4 targets |
| Sound driver (`$B9C4A` `StartPanAnim`, `$B9CF8` `ExecPanAnim`, `$B9EEA` `cfHandler`, `$BA418` `PlaySoundID`, `$BA8B8` `RefreshVolume`) | 5 | `jmp/jsr T(pc,d5.w)` | table | run; `cfJumpTable` has exactly 32 entries (`$E0`–`$FF`) |

- **No `dynamic` sites.** Every target is a ROM table or a constant.
- **No `rts`/`rte` tricks.** There is no `pea`, no 32-bit push of a code address, and no `move … ,sr` jump. Every `move.l …,-(sp)` is a paired register save, and `rte` appears only in `VBlank`'s and `HBlank`'s exit.
- **No pointers stored in RAM and called through a register.** PSII uses `jsr (a1,d0.w)` into a ROM table. The object system stores an object *id* at `(a0)`, not a routine address. So there is nothing the runtime has to fall back on.
- **Optional emulator trace check: not done.** It needs a trace logger and setup. Stage 5's runtime can compare against `analysis/indirect_targets.json` instead.

## 5. Coverage

| | instructions | bytes |
|---|---|---|
| 68000 code in the listing | 19,261 | 69,574 |
| Reached from the vectors | 19,238 | 69,504 (99.90%) |
| In the function map | 19,261 | 69,574 (100%) |

The 23 unreached instructions (13 runs) are compiled anyway as `unreferenced` entry points. None is reachable:

| Run | Reason |
|---|---|
| `$2B4`, `$2BC`, `$2C4`, `$2CC`, `$2D4`, `$2DC`, `$2E4` (a `nop` each) | Padding after each `jmp (abs).l` slot in `GameScreenTable`. Dead. |
| `$58B0` | A lone `rts` after a `dc.b` run. Dead; nothing branches to it. |
| `$60BE`–`$60C8` | The Nemesis-to-RAM entry. The source says it is not used. Its `NemDec_WriteAndAdvance` targets are still in the `jmp (a3)` set. |
| `$825A`–`$8266` | Dead input check (`andi.b #$70` on the joypad byte) after the demo-timer routine. |
| `$BA002` `cf_SetFMVol`, `$BA060` `cf_SetLFOSpd`, `$BA148` `cf_unused` | The source comments them `; unreferenced`. Not in `cfJumpTable`. |

**Unreached code labels: 3**, all dead code, none a data label or a missed target: `cf_SetFMVol` (`$BA002`), `cf_SetLFOSpd` (`$BA060`), `cf_unused` (`$BA148`).

## 6. Stage-5 prep (report only; `emit.py` untouched)

### Hook mapping

| PSIV hook | PSII counterpart | Address | First instructions |
|---|---|---|---|
| `WaitForVInt`, +4 `tst.b (flag).w` (essential) | `WaitForVBlank` | `$6B8C` | `move #$2500,sr` / `tst.b (vblank_routine).w` at +4 / `bne.s -`. Same shape: the VBlank handler clears `vblank_routine` (`$FFFFF62A`). |
| `UpdateSound`, +0 `lea ($FF5000).l,a6` (essential) | `SoundDriverInput` | `$B9886` | `btst #6,$FFFFF8`. **No match for the `lea`.** It is a 68000 sound engine in ROM (`$B9xxx`), called from `VBlank` (`jsr` at `$5B06`) every frame, with its state in `$FFFFD000`–`$FFFFD1FF`. It handles PAL double-stepping itself. Hook it at +0; there is no Z80 driver to tick. |
| `FieldObj_Move` (+`$26` `bsr.w` tile collision) | no single function | `Sprites_ChkCanMove` `$6D9C`; `CharSprites_ChkMoveDown/Left/Right` `$3870`/`$3894`/`$38D0` | `bsr.s loc_6DA4`; `btst #ButtonDown,(a3)`. PSII moves the leader in `Obj_CharactersInLevel` (`$2FFC`); the d-pad tests are in the `CharSprites_ChkMove*` set. Diagonal walking would hook there. |
| `loc_4785C` field-step begin | `SearchEncounter_PositionCheck` | `$116DA` | `tst.w (level_index).w`. Runs when the party's tile position is aligned (`$FFFFE40A`/`E40E` & `$F` == 0). The step-complete point. |
| `TransferToSRAM` +0 `lea ($FFFFF002).w,a0` | `SaveData` | `$D610` | `move.w d5,d0` (falls into `$D618`: `lea ($200001).l,a0`). Writes one slot. |
| `loc_593D4` save-page list | no equivalent | | PSII has no paged save list. The slot window is `Win_SaveSlots` (`$104BA`). |
| `loc_435B4`/`loc_43848` save-page pick, `loc_4335C` save-page title | no equivalent | | Same: a fixed 4-slot UI. |
| (save load) | `LoadSavedData` | `$D71E` | `lea ($200001).l,a0`. |
| (save verify) | `loc_D676` (checksum), `loc_D6AA` (signature), `loc_D6D4` (copy slot to its backup), `loc_D700` (verify all 4 slots, repair from backup) | `$D676`, `$D6AA`, `$D6D4`, `$D700` | |
| `loc_7EF0` battle formation | `BattleScreen` formation setup | `$82E` | `lea (EnemyBattleFormationData).l,a1`, `mulu #5`. Picks a 5-byte formation from `enemy_data_buffer` (`$FFFFCB00`). The encounter roll is at `$117E8` (`lea (EnemyFormationTable).l,a1`), which stores the formation id in `enemy_data_buffer` and sets `game_screen = ScreenID_Battle`. |
| Widescreen sprite sites (`Battle_`/`Field_FillSpriteAttributes`, `loc_44BE0`, `loc_44D02`) | `BuildSprites` / `loc_526` | `$4CA` / `$526` | One routine for every screen. X is written at `$564` (`add.w d3,d0` then `move.w d0,(a2)+`). The 80-sprite limit is at `$4D0` (`move.b #$50,(sprite_count).w`). The map-tile path `$572` uses `subi.w #$80`. There are no `subi.w #$41`/`cmpi.w #$17F` immediates, so PSIV's override cannot be copied as is. |

### Save format

- **Window:** `$200001`–`$203FFF`, odd bytes only (header: Backup RAM ID `$5241F820`, start `$200001`, end `$203FFF`). That is an 8 KB window; each byte sits at an odd address (`addq.w #2,a0`).
- **Slots:** 8 slots of `$400` data bytes (`$800` address bytes; the slot base is `d0 << 11` added to `$200001`). Slots 0–3 are the live saves; slot `n+4` is `n`'s backup. `loc_D6D4` copies a slot to `(n+4) & 7`, and `loc_D700` repairs each live slot from its backup if it fails the check.
- **Slot layout** (data bytes, copied from RAM in this order by `$D618`): `$200` bytes from `character_data_buffer` (`$FFFFC000`), `$100` from `$FFFFC700`, `$9E` from `party_members_num` (`$FFFFC600`), then `$62` from `$FFFFC69E`. The 16-bit byte-sum of the first three goes to `$FFFFC69E` first, so the checksum is stored at the start of the last chunk. Total `$400`.
- **Check:** `loc_D676` sums `$39E` bytes and compares to the next two bytes (stored high byte first).
- **Signature:** `loc_D6AA` compares `$60` bytes at `$200741 + slot*$800` against `CopyrightString` (`$D75E`): `"SEGA MEGA DRIVE (C)SEGA 1988.NOV PHANTASY STAR 2       "`. `$D75E` is 96 bytes; it must be the last bytes written to a slot, and the format check is whether it is intact.
- **Not PSIV's:** PSIV's mark is `PHANTASY STAR 4` and its multi-slot layout. `bus.c`, `savepages.c`, `autosave.c` and `arena.c` have to be replaced, not adapted.
- **Signature source:** the 96 signature bytes are the last 96 bytes of the slot, i.e. RAM `$FFFFC6A0`–`$FFFFC6FF`. New-game init copies `CopyrightString` there (`lea (CopyrightString).l,a0` / `lea $FFFFC6A0.w,a1` at `$8A92`), so it rides along in every save. An SRAM model that starts zeroed needs no signature handling of its own; the game's `loc_D700` treats a slot without it as empty.

### `loc_2019E` overflow

`loc_2019E` is script text ("Good job! You are truly a descendant of…"; the retranslation's notes tie the overflow to the Lutz scene). `LoadScript` expands it to **1,056 bytes**. `text_buffer` is at `$FFFFCD40` and holds **704 bytes** (`$2C0`), ending at `$FFFFD000`. The overflow is 352 bytes (`$160`), **`$FFFFD000`–`$FFFFD15F`**. That is the start of the **68000 sound driver's RAM** (`sound_ram` `$FFFFD000`):

| Address | Variable |
|---|---|
| `$FFD000`–`$FFD01B` | `coord_flag_e0`, `tempo_timeout`, `init_tempo_value`, `play_sound_id`, `sound_queue`, `current_sfx_priority`, `track_timer`, `special_fm3_notes`, **`paused_mode` (`$FFD012`)**, `communication_byte`, `fade_out_remain`, `fade_timeout`, `music_or_sfx` |
| `$FFD030`–`$FFD14F` | `music_tracks` (6 tracks) |
| `$FFD150`–`$FFD15F` | the first 16 bytes of `sfx_tracks` |

The retranslation's own notes call the result "the Esper mansion freeze". For a faithful stock run, the runtime must therefore keep **one flat 64 KB RAM** with no bounds check on the script expander, and the sound driver must read its state from that same RAM, not from private C variables. If the sound engine is reimplemented outside RAM, this overwrite has to be applied to it explicitly. A bounds-checked buffer would change behaviour.

## 7. Open questions and risks for stage 5

1. **The sound engine is 68000 code in ROM, driven from VBlank.** There is no Z80 driver to emulate for music. The PCM drum block (`PCMDrums`, `$BDC2A`) is the only Z80 program the source mentions, and it is not in the listing (`listing off`); how it is loaded and run is not traced here (`LoadPCMDrums` is at `$5DB8`). `emit` will compile the engine like any other code, and `runtime/` needs an FM/PSG model fed by the 68000's writes, not PSIV's Z80 + SNES bank. Decide how to handle the PCM block.
2. **The `UpdateSound` hook has no PSII shape.** Pick the `jsr (SoundDriverInput).l` call at `$5B06` or the function entry. Hooking at the call site keeps the check (`paused_mode`, PAL double-step) inside the game's own code.
3. **`HBlank` is a bare `rte`.** The HInt vector is live but does nothing. The runtime can skip raster effects. Confirm that no line interrupt is ever enabled (`vdp_reg0`/reg 10).
4. **`ErrorTrap` restarts the game** via fall-through, as above.
5. **Save format** is read from the code, not tested against a real save file. Stage 5 should check it against the first save the runtime produces.
6. **Stage-1 note:** the listing parser fix changes `ps2.lst`'s derived counts (86,387 → 86,598 lines). Anything that stored the earlier numbers should use the new ones.
7. **`runtime/` and `CMakeLists.txt` are still PSIV's** and untouched. `cart.c` rejects a 768 KB image; the SRAM window is the same `$200001`; the signature, slot layout and sound model are all different (see `HANDOFF-REPORT.md`).
8. **Retranslation as a build flag** (stage 7): `analysis/` holds addresses for the stock Rev A build only. With options on, addresses shift and `manual_targets.toml` would need regenerating (its table bases are addresses, not labels). Label-keyed entries would make that cheaper.
