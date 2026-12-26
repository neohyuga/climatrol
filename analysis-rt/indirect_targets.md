# Climatrol indirect jumps (resolve.py)

124 indirect sites, 0 `trap #2` callers; 26080/26477 listed instructions reachable from the vectors; 47 unreferenced code runs (397 instructions) compiled anyway; 918 functions; 6 discovery rounds.

Function entry points by reason: call 543, indirect 282, unreferenced 47, data 42, imm 8, vector 4

| confidence | sites |
|---|---|
| high | 124 |

| kind | sites |
|---|---|
| pc_branch_table | 115 |
| pc_offset_table | 5 |
| manual_table | 3 |
| manual | 1 |

`trap #2` callers: 

## Not high confidence

| addr | function | insn | kind | conf | targets | notes |
|---|---|---|---|---|---|---|

## Classification

| class | sites |
|---|---|
| table | 120 |
| manual | 4 |

## Coverage

68000 code in the listing: 26477 instructions, 92792 bytes.
Reached from the vectors: 26080 instructions, 91714 bytes (98.84%).
In the function map (reached plus unreferenced runs compiled anyway): 26423 instructions, 92588 bytes (99.78%).

Code labels not reached: loc_3B56 ($3B56), loc_3B64 ($3B64), loc_3B68 ($3B68), loc_3B7C ($3B7C), loc_3BB0 ($3BB0), loc_3BB2 ($3BB2), DrawScriptToVDP_Stock ($961E), StateEntry_ActionIndex ($A438), loc_A44C ($A44C), StateEntry_OpenedActionIndex ($A45A), loc_A462 ($A462), loc_A474 ($A474), loc_A486 ($A486), Menu_StrngEntry ($AA6E), StrngEntry_ActionIndex ($AA78), loc_AA94 ($AA94), loc_AAB8 ($AAB8), loc_D2DC ($D2DC), loc_D2E4 ($D2E4), loc_EB32 ($EB32), loc_EB46 ($EB46), loc_EB52 ($EB52), loc_EB78 ($EB78), Script_ProcessCharNames ($112A2), cf_SetFMVol ($BA002), cf_SetLFOSpd ($BA060), cf_unused ($BA148), VWF_Draw_Stock ($CBDD0)

## Every indirect site

| addr | in | insn | pattern | class | targets | notes |
|---|---|---|---|---|---|---|
| $2A8 | MainGameLoop+$A | `jsr	$2AE(pc,d0.w)` | pc_branch_table | table | 7: GameScreenTable .. PtrScreen_Intro | no index mask; bounded by the run of branch instructions |
| $326 | RunObject+$E | `jsr	(a1,d0.w)` | manual_table | manual | 69: ObjectTable .. sub_792 | manual: RunObject: ObjectTable-4 base, id 0 returns early, ids $01-$45 run to loc_796 |
| $14F4 | Obj_RedRectangleCursor+$6 | `jsr	$14FA(pc,d0.w)` | pc_branch_table | table | 2: ObjRRC_Index .. sub_14FE | no index mask; bounded by the run of branch instructions |
| $15DC | Obj_InputWindowBlinkCursor+$6 | `jsr	$15E2(pc,d0.w)` | pc_branch_table | table | 2: ObjIWBC_Index .. sub_15E6 | no index mask; bounded by the run of branch instructions |
| $1786 | Obj_NameDestinationTile+$6 | `jsr	$178C(pc,d0.w)` | pc_branch_table | table | 2: ObjQMBC_Index .. sub_1790 | no index mask; bounded by the run of branch instructions |
| $1810 | Obj_RedRectCursorBattle+$6 | `jsr	$1816(pc,d0.w)` | pc_branch_table | table | 2: ObjRRCB_Index .. sub_181A | no index mask; bounded by the run of branch instructions |
| $1888 | Obj_TriangleCursCharSelection+$6 | `jsr	$188E(pc,d0.w)` | pc_branch_table | table | 2: ObjTCCSel_Index .. sub_1892 | no index mask; bounded by the run of branch instructions |
| $196A | Obj_TriangleCursCommSelect+$6 | `jsr	$1970(pc,d0.w)` | pc_branch_table | table | 2: ObjTCCS_Index .. sub_1974 | no index mask; bounded by the run of branch instructions |
| $1A02 | Obj_ExplosionTylerSpaceship+$6 | `jsr	$1A08(pc,d0.w)` | pc_branch_table | table | 2: ObjETS_Index .. sub_1A0C | no index mask; bounded by the run of branch instructions |
| $1A62 | Obj_EndingUFO+$6 | `jsr	$1A68(pc,d0.w)` | pc_branch_table | table | 2: ObjEU_Index .. sub_1A6C | no index mask; bounded by the run of branch instructions |
| $1AD0 | Obj_CharactersBattle+$6 | `jsr	$1AD6(pc,d0.w)` | pc_branch_table | table | 4: ObjCB_Index .. sub_1AE2 | no index mask; bounded by the run of branch instructions |
| $1D4C | loc_1D34+$18 | `jmp	$1D50(pc,d0.w)` | pc_branch_table | table | 4: Battle_CommandUsedIndex .. sub_1D5C | index mask $C: 4 of 4 run entries in range |
| $1FE6 | loc_1FDA+$C | `jmp	$1FF4(pc,d0.w)` | pc_branch_table | table | 52: TechniqueActionIndex .. sub_20C4 | entry 0 ($1FF4) is not a table entry; table starts at $1FF8; index mask $FC: 52 of 52 run entries in range |
| $2600 | loc_25FA+$6 | `jmp	(a2,d0.w)` | manual_table | manual | 14: ItemUsedIndex .. sub_2638 | manual: ItemUsedIndex table, lea at $2588/$2594, run of 14 bra.w ends at $263C |
| $28A4 | loc_289E+$6 | `jsr	$28AA(pc,d0.w)` | pc_branch_table | table | 2: loc_28AA .. sub_28AE | no index mask; bounded by the run of branch instructions |
| $28F8 | loc_28F2+$6 | `jsr	$28FE(pc,d0.w)` | pc_branch_table | table | 2: loc_28FE .. sub_2902 | no index mask; bounded by the run of branch instructions |
| $2930 | loc_292A+$6 | `jsr	$2936(pc,d0.w)` | pc_branch_table | table | 2: loc_2936 .. sub_293A | no index mask; bounded by the run of branch instructions |
| $296A | Obj_EnemiesBattle+$6 | `jsr	$2970(pc,d0.w)` | pc_branch_table | table | 5: ObjEnmBattle_Index .. sub_2980 | no index mask; bounded by the run of branch instructions |
| $2C9E | Enemy_ProcessTechnique+$10 | `jmp	$2C9A(pc,d6.w)` | pc_branch_table | table | 18: EnemyTechniqueTable .. sub_2CE6 | entry 0 ($2C9A) is not a table entry; table starts at $2CA2; index mask $7C: 18 of 18 run entries in range |
| $316C | loc_3166+$6 | `jsr	$3172(pc,d0.w)` | pc_branch_table | table | 2: loc_3172 .. sub_3176 | no index mask; bounded by the run of branch instructions |
| $31C2 | loc_31BC+$6 | `jsr	$31C8(pc,d0.w)` | pc_branch_table | table | 2: loc_31C8 .. sub_31CC | no index mask; bounded by the run of branch instructions |
| $3224 | loc_321E+$6 | `jsr	$322A(pc,d0.w)` | pc_branch_table | table | 2: loc_322A .. sub_322E | no index mask; bounded by the run of branch instructions |
| $3256 | loc_3250+$6 | `jsr	$325C(pc,d0.w)` | pc_branch_table | table | 2: loc_325C .. sub_3260 | no index mask; bounded by the run of branch instructions |
| $36DE | loc_36D8+$6 | `jsr	$36EC(pc,d0.w)` | pc_branch_table | table | 2: ObjCL_Index .. sub_36F0 | no index mask; bounded by the run of branch instructions |
| $3B00 | loc_3AFA+$6 | `jsr	$3B0E(pc,d0.w)` | pc_branch_table | table | 3: ObjFlwngChar_Index .. sub_3B16 | no index mask; bounded by the run of branch instructions |
| $3BC6 | Obj_MotaYoungMan+$C | `jsr	$3BCC(pc,d0.w)` | pc_branch_table | table | 3: ObjMtYngMan_index .. sub_3BD4 | no index mask; bounded by the run of branch instructions |
| $3D8A | Obj_MotaYoungWoman+$C | `jsr	$3D90(pc,d0.w)` | pc_branch_table | table | 3: ObjMtYngWoman_index .. sub_3D98 | no index mask; bounded by the run of branch instructions |
| $3F4E | Obj_MotaOldMan+$C | `jsr	$3F54(pc,d0.w)` | pc_branch_table | table | 3: ObjMtOldMan_Index .. sub_3F5C | no index mask; bounded by the run of branch instructions |
| $3F9A | Obj_MotaChild+$C | `jsr	$3FA0(pc,d0.w)` | pc_branch_table | table | 3: ObjMtChild_Index .. sub_3FA8 | no index mask; bounded by the run of branch instructions |
| $3FE6 | Obj_Dezolian+$C | `jsr	$3FEC(pc,d0.w)` | pc_branch_table | table | 3: loc_3FEC .. sub_3FF4 | no index mask; bounded by the run of branch instructions |
| $4294 | loc_4288+$C | `jsr	$429A(pc,d0.w)` | pc_branch_table | table | 3: loc_429A .. sub_42A2 | no index mask; bounded by the run of branch instructions |
| $455A | Obj_MuskCat+$C | `jsr	$4560(pc,d0.w)` | pc_branch_table | table | 3: ObjMuskCat_Index .. sub_4568 | no index mask; bounded by the run of branch instructions |
| $47D6 | Obj_MotaYoungMan2+$C | `jsr	$47DC(pc,d0.w)` | pc_branch_table | table | 3: loc_47DC .. sub_47E4 | no index mask; bounded by the run of branch instructions |
| $4822 | Obj_MotaYoungWoman2+$C | `jsr	$4828(pc,d0.w)` | pc_branch_table | table | 3: loc_4828 .. sub_4830 | no index mask; bounded by the run of branch instructions |
| $486E | Obj_MotaOldMan2+$C | `jsr	$4874(pc,d0.w)` | pc_branch_table | table | 3: loc_4874 .. sub_487C | no index mask; bounded by the run of branch instructions |
| $48BA | Obj_MotaChild2+$C | `jsr	$48C0(pc,d0.w)` | pc_branch_table | table | 3: loc_48C0 .. sub_48C8 | no index mask; bounded by the run of branch instructions |
| $4906 | Obj_JetScooter+$C | `jsr	$490C(pc,d0.w)` | pc_branch_table | table | 2: ObjJetSctr_Index .. sub_4910 | no index mask; bounded by the run of branch instructions |
| $4B2E | loc_4B28+$6 | `jsr	$4B34(pc,d0.w)` | pc_branch_table | table | 3: loc_4B34 .. sub_4B3C | no index mask; bounded by the run of branch instructions |
| $4BB6 | loc_4BB0+$6 | `jsr	$4BBC(pc,d0.w)` | pc_branch_table | table | 3: loc_4BBC .. sub_4BC4 | no index mask; bounded by the run of branch instructions |
| $4C3E | loc_4C38+$6 | `jsr	$4C44(pc,d0.w)` | pc_branch_table | table | 3: loc_4C44 .. sub_4C4C | no index mask; bounded by the run of branch instructions |
| $4CC6 | loc_4CC0+$6 | `jsr	$4CCC(pc,d0.w)` | pc_branch_table | table | loc_4CCC | no index mask; bounded by the run of branch instructions |
| $4D02 | loc_4CFC+$6 | `jsr	$4D08(pc,d0.w)` | pc_branch_table | table | 4: loc_4D08 .. sub_4D14 | no index mask; bounded by the run of branch instructions |
| $4DE4 | loc_4DD8+$C | `jsr	$4DEA(pc,d0.w)` | pc_branch_table | table | loc_4DEA | no index mask; bounded by the run of branch instructions |
| $4E10 | Obj_Darum+$C | `jsr	$4E16(pc,d0.w)` | pc_branch_table | table | 5: ObjDarum_Index .. sub_4E26 | no index mask; bounded by the run of branch instructions |
| $4F14 | Obj_Teim+$C | `jsr	$4F1A(pc,d0.w)` | pc_branch_table | table | 7: ObjTeim_Index .. sub_4F32 | no index mask; bounded by the run of branch instructions |
| $5052 | loc_504C+$6 | `jsr	$5058(pc,d0.w)` | pc_branch_table | table | 2: loc_5058 .. sub_505C | no index mask; bounded by the run of branch instructions |
| $50BA | loc_50AE+$C | `jsr	$50C0(pc,d0.w)` | pc_branch_table | table | 4: loc_50C0 .. sub_50CC | no index mask; bounded by the run of branch instructions |
| $51BC | Obj_RandomExplosion+$6 | `jsr	$51C2(pc,d0.w)` | pc_branch_table | table | 2: loc_51C2 .. sub_51C6 | no index mask; bounded by the run of branch instructions |
| $5272 | Obj_Esper+$C | `jsr	$5278(pc,d0.w)` | pc_branch_table | table | 2: loc_5278 .. sub_527C | no index mask; bounded by the run of branch instructions |
| $52CE | Obj_DeadBody+$C | `jsr	$52D4(pc,d0.w)` | pc_branch_table | table | 2: loc_52D4 .. sub_52D8 | no index mask; bounded by the run of branch instructions |
| $5312 | Obj_MovingEsper+$C | `jsr	$5318(pc,d0.w)` | pc_branch_table | table | 5: loc_5318 .. sub_5328 | no index mask; bounded by the run of branch instructions |
| $5414 | loc_5408+$C | `jsr	$541A(pc,d0.w)` | pc_branch_table | table | 2: loc_541A .. sub_541E | no index mask; bounded by the run of branch instructions |
| $5458 | Obj_Neifirst+$C | `jsr	$545E(pc,d0.w)` | pc_branch_table | table | 2: ObjNeifirst_Index .. sub_5462 | no index mask; bounded by the run of branch instructions |
| $54A6 | loc_549A+$C | `jsr	$54AC(pc,d0.w)` | pc_branch_table | table | 2: loc_54AC .. sub_54B0 | no index mask; bounded by the run of branch instructions |
| $5500 | loc_54FA+$6 | `jsr	$5506(pc,d0.w)` | pc_branch_table | table | 2: loc_5506 .. sub_550A | no index mask; bounded by the run of branch instructions |
| $5538 | loc_5532+$6 | `jsr	$553E(pc,d0.w)` | pc_branch_table | table | 2: loc_553E .. sub_5542 | no index mask; bounded by the run of branch instructions |
| $5570 | loc_556A+$6 | `jsr	$5576(pc,d0.w)` | pc_branch_table | table | 2: loc_5576 .. sub_557A | no index mask; bounded by the run of branch instructions |
| $55AE | Obj_InvisibleBlock+$C | `jsr	$55B4(pc,d0.w)` | pc_branch_table | table | 2: loc_55B4 .. sub_55B8 | no index mask; bounded by the run of branch instructions |
| $55EA | Obj_InvisibleBlock2+$C | `jsr	$55F0(pc,d0.w)` | pc_branch_table | table | 2: loc_55F0 .. sub_55F4 | no index mask; bounded by the run of branch instructions |
| $5622 | Obj_DezoTreasureChest+$6 | `jsr	$5628(pc,d0.w)` | pc_branch_table | table | 2: loc_5628 .. sub_562C | no index mask; bounded by the run of branch instructions |
| $5682 | Obj_MotaTreasureChest+$6 | `jsr	$5688(pc,d0.w)` | pc_branch_table | table | 2: loc_5688 .. sub_568C | no index mask; bounded by the run of branch instructions |
| $56CE | Obj_OpenableDoor+$C | `jsr	$56D4(pc,d0.w)` | pc_branch_table | table | 4: loc_56D4 .. sub_56E0 | no index mask; bounded by the run of branch instructions |
| $576A | Obj_DestroyableDoor+$C | `jsr	$5770(pc,d0.w)` | pc_branch_table | table | 4: loc_5770 .. sub_577C | no index mask; bounded by the run of branch instructions |
| $5810 | loc_580A+$6 | `jsr	$5816(pc,d0.w)` | pc_branch_table | table | 3: loc_5816 .. sub_581E | no index mask; bounded by the run of branch instructions |
| $58B8 | Obj_PushStartButton+$6 | `jsr	$58BE(pc,d0.w)` | pc_branch_table | table | 2: ObjPSB_Index .. sub_58C2 | no index mask; bounded by the run of branch instructions |
| $592E | Obj_CopyrightText+$6 | `jsr	$5934(pc,d0.w)` | pc_branch_table | table | 2: ObjCT_Index .. sub_5938 | no index mask; bounded by the run of branch instructions |
| $596C | Obj_Spaceship+$6 | `jsr	$5972(pc,d0.w)` | pc_branch_table | table | 2: loc_5972 .. sub_5976 | no index mask; bounded by the run of branch instructions |
| $5A00 | loc_59FA+$6 | `jsr	$5A06(pc,d0.w)` | pc_branch_table | table | 3: loc_5A06 .. sub_5A0E | no index mask; bounded by the run of branch instructions |
| $5AF4 | VBlank+$64 | `jsr	$5B18(pc,d0.w)` | pc_branch_table | table | 9: VBlankIndexTable .. sub_5B3C | entry 0 ($5B18) is not a table entry; table starts at $5B1C; index mask $3C: 9 of 9 run entries in range |
| $6136 | loc_612E+$8 | `jmp	(a3)` | manual | manual | 4: NemDec_WriteAndStay .. NemDec_WriteAndAdvance_XOR | manual: NemDec_WriteAndStay $616E, _XOR $6178, WriteAndAdvance $6184, _XOR $618E (labels in ps2.lst) |
| $9A2A | loc_9A20+$A | `jmp	$9A2E(pc,d0.w)` | pc_branch_table | table | 5: Menu_FirstWindowEntries .. sub_9A3E | index mask $1C: 5 of 5 run entries in range |
| $9A48 | Menu_ItemEntry+$6 | `jmp	$9A48(pc,d1.w)` | pc_branch_table | table | 4: Menu_Item_RoutineIndex .. sub_9A58 | entry 0 ($9A48) is not a table entry; table starts at $9A4C; index mask $1C: 4 of 4 run entries in range |
| $9AB4 | Menu_Item_RoutineItemActionEntries+$A | `jmp	$9AB8(pc,d0.w)` | pc_branch_table | table | 3: ItemActionEntries .. sub_9AC0 | index mask $C: 3 of 3 run entries in range |
| $9B36 | ItemAction_UseEntry+$72 | `jmp	$9B3A(pc,d0.w)` | pc_branch_table | table | 23: UsedItemActionIndex .. sub_9B92 | index mask $1FC: 23 of 23 run entries in range |
| $A34C | loc_A342+$A | `jmp	$A350(pc,d0.w)` | pc_branch_table | table | 2: loc_A350 .. sub_A354 | index mask $C: 2 of 2 run entries in range |
| $A3D8 | ItemToss_ProcessAction+$A | `jmp	$A3DC(pc,d0.w)` | pc_branch_table | table | 2: ItemToss_ResultIndex .. sub_A3E0 | index mask $4: 2 of 3 run entries in range |
| $A566 | Menu_TechEntry+$6 | `jmp	$A566(pc,d1.w)` | pc_branch_table | table | 3: TechEntry_ActionIndex .. sub_A572 | entry 0 ($A566) is not a table entry; table starts at $A56A; index mask $1C: 3 of 3 run entries in range |
| $A624 | loc_A5D4+$50 | `jmp	$A628(pc,d0.w)` | pc_branch_table | table | 13: Level_TechEffectIndex .. sub_A658 | index mask $FC: 13 of 13 run entries in range |
| $AAC2 | Menu_EqpEntry+$6 | `jmp	$AAC2(pc,d1.w)` | pc_branch_table | table | 5: EqpEntry_ActionIndex .. sub_AAD6 | entry 0 ($AAC2) is not a table entry; table starts at $AAC6; index mask $1C: 5 of 5 run entries in range |
| $AF24 | loc_AF1A+$A | `jmp	$AF28(pc,d0.w)` | pc_branch_table | table | 19: BuildingIndex .. PtrBuilding_EsperMansion | index mask $7C: 19 of 19 run entries in range |
| $AF7A | Building_RolfHouseStart+$6 | `jmp	$AF7A(pc,d1.w)` | pc_branch_table | table | 4: RolfHouseSt_EventIndex .. sub_AF8A | entry 0 ($AF7A) is not a table entry; table starts at $AF7E; index mask $1C: 4 of 4 run entries in range |
| $B01E | Building_RolfHouse+$6 | `jmp	$B01E(pc,d1.w)` | pc_branch_table | table | 11: RolfHouse_EventIndex .. sub_B04A | entry 0 ($B01E) is not a table entry; table starts at $B022; index mask $3C: 11 of 11 run entries in range |
| $B0F6 | loc_B0EC+$A | `jmp	$B0FA(pc,d0.w)` | pc_branch_table | table | 3: RolfHouse_OptionIndex .. sub_B102 | index mask $C: 3 of 3 run entries in range |
| $B3F8 | Building_DataMemory+$E | `jmp	$B40E(pc,d1.w)` | pc_branch_table | table | 14: DataMemEventIndex .. sub_B446 | entry 0 ($B40E) is not a table entry; table starts at $B412; index mask $3C: 14 of 14 run entries in range |
| $B674 | Building_CloneLab+$E | `jmp	$B68A(pc,d1.w)` | pc_branch_table | table | 8: CloneLabEventIndex .. sub_B6AA | entry 0 ($B68A) is not a table entry; table starts at $B68E; index mask $3C: 8 of 8 run entries in range |
| $B836 | Building_Hospital+$E | `jmp	$B84C(pc,d1.w)` | pc_branch_table | table | 11: HospitalEventIndex .. sub_B878 | entry 0 ($B84C) is not a table entry; table starts at $B850; index mask $3C: 11 of 11 run entries in range |
| $BA62 | WeaponStoreEventDispatch+$6 | `jmp	$BA7C(pc,d1.w)` | pc_branch_table | table | 10: WeaponStoreEventIndex .. sub_BAA4 | entry 0 ($BA7C) is not a table entry; table starts at $BA80; index mask $3C: 10 of 10 run entries in range |
| $BBF8 | ArmorStoreEventDispatch+$6 | `jmp	$BC12(pc,d1.w)` | pc_branch_table | table | 10: ArmorStoreEventIndex .. sub_BC3A | entry 0 ($BC12) is not a table entry; table starts at $BC16; index mask $3C: 10 of 10 run entries in range |
| $BD8E | ItemStoreEventDispatch+$6 | `jmp	$BDA8(pc,d1.w)` | pc_branch_table | table | 16: ItemStoreEventIndex .. sub_BDE8 | entry 0 ($BDA8) is not a table entry; table starts at $BDAC; index mask $7C: 16 of 16 run entries in range |
| $C04A | Building_CentralTowerOutside+$6 | `jmp	$C04A(pc,d1.w)` | pc_branch_table | table | 6: CentralTowOutEventIndex .. sub_C062 | entry 0 ($C04A) is not a table entry; table starts at $C04E; index mask $1C: 6 of 6 run entries in range |
| $C144 | Building_CentralTowerRoom+$E | `jmp	$C15E(pc,d1.w)` | pc_branch_table | table | 16: CentTowRoomEventIndex .. sub_C19E | entry 0 ($C15E) is not a table entry; table starts at $C162; index mask $7C: 16 of 16 run entries in range |
| $C3A4 | Building_Library+$E | `jmp	$C3BA(pc,d1.w)` | pc_branch_table | table | 10: LibraryEventIndex .. sub_C3E2 | entry 0 ($C3BA) is not a table entry; table starts at $C3BE; index mask $3C: 10 of 10 run entries in range |
| $C4FC | Building_Roof+$E | `jmp	$C512(pc,d1.w)` | pc_branch_table | table | 5: RoofEventIndex .. sub_C526 | entry 0 ($C512) is not a table entry; table starts at $C516; index mask $3C: 5 of 5 run entries in range |
| $C64E | Building_UstvestiaHouse+$E | `jmp	$C664(pc,d1.w)` | pc_branch_table | table | 15: UstvesHouseEventIndex .. sub_C6A0 | entry 0 ($C664) is not a table entry; table starts at $C668; index mask $3C: 15 of 15 run entries in range |
| $C8AE | Building_InventorHouse+$E | `jmp	$C8AE(pc,d1.w)` | pc_branch_table | table | 6: GumInvHouseEventIndex .. sub_C8C6 | entry 0 ($C8AE) is not a table entry; table starts at $C8B2; index mask $3C: 6 of 6 run entries in range |
| $C96E | Building_CentralTowerGovernor+$6 | `jmp	$C96E(pc,d1.w)` | pc_branch_table | table | 7: ContTowGoverEventIndex .. sub_C98A | entry 0 ($C96E) is not a table entry; table starts at $C972; index mask $1C: 7 of 7 run entries in range |
| $CA7C | TeleportStationEventDispatch+$6 | `jmp	$CAA2(pc,d1.w)` | pc_branch_table | table | 6: TeleptStnEventIndex .. sub_CABA | entry 0 ($CAA2) is not a table entry; table starts at $CAA6; index mask $3C: 6 of 6 run entries in range |
| $CBD4 | Building_GairaControlPanel+$6 | `jmp	$CBD4(pc,d1.w)` | pc_branch_table | table | 4: GairaConPanEventIndex .. sub_CBE4 | entry 0 ($CBD4) is not a table entry; table starts at $CBD8; index mask $1C: 4 of 4 run entries in range |
| $CC50 | Building_TylerSpaceship+$6 | `jmp	$CC50(pc,d1.w)` | pc_branch_table | table | 10: TylerSpcshipEventIndex .. sub_CC78 | entry 0 ($CC50) is not a table entry; table starts at $CC54; index mask $3C: 10 of 10 run entries in range |
| $CEEE | Building_EsperMansion+$E | `jmp	$CEEE(pc,d1.w)` | pc_branch_table | table | 6: EspMansionEventIndex .. sub_CF06 | entry 0 ($CEEE) is not a table entry; table starts at $CEF2; index mask $1C: 6 of 6 run entries in range |
| $D164 | IntroScr_RunRoutine+$A | `jmp	$D168(pc,d0.w)` | pc_branch_table | table | 2: IntroScr_EventIndex .. sub_D16C | index mask $4: 2 of 2 run entries in range |
| $D176 | IntroScr_EventSelectGame+$6 | `jmp	$D176(pc,d1.w)` | pc_branch_table | table | 18: loc_D17A .. sub_D1BE | entry 0 ($D176) is not a table entry; table starts at $D17A; index mask $7C: 18 of 18 run entries in range |
| $D1CC | loc_D1C2+$A | `jmp	$D1D0(pc,d1.w)` | pc_branch_table | table | 4: loc_D1D0 .. sub_D1DC | index mask $C: 4 of 4 run entries in range |
| $D4FE | IntroScr_EventStartGame+$6 | `jmp	$D4FE(pc,d1.w)` | pc_branch_table | table | 5: loc_D502 .. sub_D512 | entry 0 ($D4FE) is not a table entry; table starts at $D502; index mask $1C: 5 of 5 run entries in range |
| $D86E | loc_D862+$C | `jmp	$D876(pc,d0.w)` | pc_branch_table | table | 4: AButton_ObjTypeIndex .. sub_D882 | index mask $C: 4 of 4 run entries in range |
| $D8A2 | ObjType_Events+$1C | `jmp	$D8A6(pc,d1.w)` | pc_branch_table | table | 65: EventType_DialogueIndex .. sub_D9A6 | index mask $1FC: 65 of 65 run entries in range |
| $E998 | ObjType_TeimDarum+$1A | `jmp	$E998(pc,d1.w)` | pc_branch_table | table | 3: loc_E99C .. sub_E9A4 | entry 0 ($E998) is not a table entry; table starts at $E99C; index mask $7C: 3 of 3 run entries in range |
| $EB18 | BattleScreen_RunRoutine+$C | `jmp	$EB1C(pc,d0.w)` | pc_branch_table | table | 4: BattleScreen_EventIndex .. Battle_EventIndex_Standby | index mask $C: 4 of 9 run entries in range |
| $EC70 | loc_EC5C+$14 | `jmp	$EC8E(pc,d0.w)` | pc_branch_table | table | 4: Battle_CommandActionIndex .. sub_EC9A | index mask $C: 4 of 4 run entries in range |
| $EFDC | Battle_EventIndex_Fighting+$6 | `jmp	$EFDC(pc,d1.w)` | pc_branch_table | table | 9: BattleEvent_Fighting_Routines .. sub_F000 | entry 0 ($EFDC) is not a table entry; table starts at $EFE0; index mask $3C: 9 of 9 run entries in range |
| $F44C | Battle_EventIndex_RunOption+$6 | `jmp	$F44C(pc,d1.w)` | pc_branch_table | table | 4: RunOption_EventIndex .. sub_F45C | entry 0 ($F44C) is not a table entry; table starts at $F450; index mask $1C: 4 of 4 run entries in range |
| $B9C4A | StartPanAnim+$16 | `jmp	$B9C4E(pc,d5.w)` | pc_branch_table | table | 7: StartPAJmpTbl .. sub_B9C66 | no index mask; bounded by the run of branch instructions |
| $B9CF8 | ExecPanAnim+$C | `jmp	$B9CFC(pc,d5.w)` | pc_branch_table | table | 8: ExecPAJmpTbl .. loc_B9D18 | no index mask; bounded by the run of branch instructions |
| $B9EEA | cfHandler+$C | `jsr	$B9EF2(pc,d5.w)` | pc_branch_table | table | 32: cfJumpTable .. sub_B9F6E | no index mask; bounded by the run of branch instructions |
| $BA418 | PlaySnd_Command+$C | `jsr	$BA420(pc,d0.w)` | pc_branch_table | table | 2: CmdJumpTable .. sub_BA424 | no index mask; bounded by the run of branch instructions |
| $BA8B8 | RefreshVolume+$A | `jmp	$BA8BC(pc,d5.w)` | pc_branch_table | table | 8: loc_BA8BC .. sub_BA8D8 | no index mask; bounded by the run of branch instructions |
| $CF42E | PM_Stock+$18 | `rts` | manual_table | manual | 117: WindowsIndexTable .. sub_F7BE | manual: PM_Stock: target entry of WindowsIndexTable(d0*4) pushed over the return address, then rts |
| $D26DE | BM_Standby+$26 | `jmp	$D26E4(pc,d1.w)` | pc_offset_table | table | 8: BM_RoutinesEnd .. BM_Retreat |  |
| $D285C | MAC_NotSave+$1A | `jmp	$D2862(pc,d1.w)` | pc_offset_table | table | 11: MACF_RoutinesEnd .. MACF_Notice |  |
| $D2F8A | MAC_Window+$10 | `jmp	$D2F90(pc,d0.w)` | pc_offset_table | table | 6: BM_Window .. MAC_TargetWindow |  |
| $D35CA | MAC_CmdArtEnd+$E | `jmp	$D35D0(pc,d1.w)` | pc_offset_table | table | 9: FS_RoutinesEnd .. FS_Done |  |
| $D3DB0 | FL_MenuEntry+$E | `jmp	$D3DB6(pc,d1.w)` | pc_offset_table | table | 5: FL_RoutinesEnd .. FL_Answer |  |
| $A456 | loc_A44C+$A | `jmp	$A45A(pc,d0.w)` | pc_branch_table | table | 2: StateEntry_OpenedActionIndex .. sub_A45E | index mask $C: 2 of 2 run entries in range; in unreferenced code |
| $AA74 | Menu_StrngEntry+$6 | `jmp	$AA74(pc,d1.w)` | pc_branch_table | table | 4: StrngEntry_ActionIndex .. sub_AA84 | entry 0 ($AA74) is not a table entry; table starts at $AA78; index mask $1C: 4 of 4 run entries in range; in unreferenced code |
