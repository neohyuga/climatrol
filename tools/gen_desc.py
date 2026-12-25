#!/usr/bin/env python3
"""The item and technique descriptions the port draws (climatrol/desc.c), as build/delta-rt/rt_desc.c.

Written for this port from the game's own tables and code (what each effect routine does), not taken from
another patch. Equipment lines are made from the item records; the port adds who in the party can wear it.
Each description is one or two lines of at most 192 px in the retranslation's proportional face.
Run by tools/build_edition.py, which passes the built ROM and its listing.
"""
import json
import re

# Items that are not equipment, by id.
ITEMS = {
    0x01: ("A small key.", "Opens a locked door."),
    0x02: ("An explosive.", "Blasts open a way."),
    0x03: ("A key in the shape of a tube.", None),
    0x04: ("A gum made from Maruera leaves.", None),
    0x05: ("A green ID card.", None),
    0x06: ("A blue ID card.", None),
    0x07: ("A yellow ID card.", None),
    0x08: ("A red ID card.", None),
    0x09: ("A threatening note.", "Use it to read it."),
    0x0A: ("The Biosystems lab's records.", "Use it to look at it."),
    0x0B: ("A soft leaf from a Maruera tree.", None),
    0x0C: ("A ring that will not be parted from", "its owner."),
    0x0D: ("A prism with a strange brilliance.", None),
    0x0E: ("Returns the party to a town", "already visited."),
    0x0F: ("Takes the party out of a dungeon.", None),
    0x10: ("Returns the party to a town", "already visited."),
    0x11: ("Restores 20 HP to one ally.", None),
    0x12: ("Restores 60 HP to one ally.", None),
    0x13: ("Restores all of one ally's HP.", None),
    0x14: ("Cures one ally's poison.", None),
    0x15: ("Restores all HP to the whole party.", None),
    0x16: ("Revives a fallen ally.", None),
    0x7C: ("Darum's daughter.", None),
    0x7D: ("Calls Data Memory from anywhere.", "Use it to save."),
    0x7E: ("A statue of Tyron.", None),
    0x7F: ("A key item.", None),
}

# Techniques, by id; the TP cost is added to the second line.
TECHS = {
    0x01: "Fire damage to one enemy.",
    0x02: "Strong fire damage to one enemy.",
    0x03: "Fierce fire damage to one enemy.",
    0x04: "Wind damage to a group of enemies.",
    0x05: "Strong wind damage to a group.",
    0x06: "Fierce wind damage to a group.",
    0x07: "Gravity damage to all enemies.",
    0x08: "Strong gravity damage to all enemies.",
    0x09: "Fierce gravity damage to all enemies.",
    0x0A: "Light damage to one enemy.",
    0x0B: "Strong light damage to one enemy.",
    0x0C: "Fierce light damage to one enemy.",
    0x0D: "Raises the user's Attack and Agility.",
    0x0E: "Drains an enemy's HP into the user.",
    0x0F: "Damages a group of machines.",
    0x10: "Destroys a machine. Fails on bosses.",
    0x11: "Silences a machine's techniques.",
    0x12: "Damages one machine.",
    0x13: "Strongly damages one machine.",
    0x14: "Fiercely damages one machine.",
    0x15: "Damages all machines.",
    0x16: "Strongly damages all machines.",
    0x17: "Fiercely damages all machines.",
    0x18: "Damages one biological enemy.",
    0x19: "Damages all biological enemies.",
    0x1A: "Destroys a living foe. Fails on bosses.",
    0x1B: "Destroys a group of living foes.",
    0x1C: "Silences a biological enemy.",
    0x1D: "Confuses a biological enemy.",
    0x1E: "Paralyzes a biological enemy.",
    0x1F: "The party escapes from living foes.",
    0x20: "Confuses a group of machines.",
    0x21: "Paralyzes a machine.",
    0x22: "Raises one ally's Defense.",
    0x23: "Raises the whole party's Defense.",
    0x24: "Raises a barrier around the party.",
    0x25: "Raises one ally's Agility.",
    0x26: "Raises the whole party's Agility.",
    0x27: "Restores 20 HP to one ally.",
    0x28: "Restores 60 HP to one ally.",
    0x29: "Restores all of one ally's HP.",
    0x2A: "Restores 20 HP to the whole party.",
    0x2B: "Restores 60 HP to the whole party.",
    0x2C: "Restores all HP to the whole party.",
    0x2D: "Restores an ally. The user falls.",
    0x2E: "Restores the party. The user falls.",
    0x2F: "Cures one ally's poison.",
    0x30: "Revives a fallen ally.",
    0x31: "Returns to a town already visited.",
    0x32: "Takes the party out of a dungeon.",
    0x33: "Plays a melody.",
    0x34: "Huge damage to all. Costs party HP.",
}

KINDS = {1: "Headgear", 2: "One-handed weapon", 3: "Two-handed weapon", 4: "Body armor", 5: "Footwear"}
# What equipment casts when used in battle (ItemUsedIndex and CommandUsed_Item in ps2.asm), by item id.
CASTS = {0x20: 0x28, 0x21: 0x24, 0x22: 0x04, 0x23: 0x26, 0x24: 0x05, 0x36: 0x28, 0x37: 0x07, 0x38: 0x07,
         0x39: 0x07, 0x4F: 0x28, 0x50: 0x1F, 0x51: 0x28, 0x67: 0x02}
LINE_PX = 192


def labels(listing, *names):
    out = {}
    for n in names:
        m = re.search(rb"/\s*([0-9A-F]+)\s*:\s+%s:" % n.encode(), listing)
        if not m:
            raise SystemExit(f"gen_desc: no label {n} in the listing")
        out[n] = int(m.group(1), 16)
    return out


ANIMS = ("Idle", "Attack", "Technique")


def generate(rom, listing, script_json, encode, out):
    at = labels(listing, "InventoryData", "TechniqueData", "EnemyData", "loc_6A18", "loc_6A8C", "VWF_Font", "VWF_Width",
                "loc_2601A", "loc_26118", "loc_26216", "loc_26314", "loc_26414", "PtrWin_SaveSlots")
    seg = json.loads(script_json.read_text(encoding="utf-8"))["segments"]
    tech_names = [r["en"] for r in seg["techs"]["runs"]]
    items = {}
    for i in range(1, 128):
        r = rom[at["InventoryData"] + 16 * i:at["InventoryData"] + 16 * i + 16]
        part, attack, defense = r[12] & 7, r[14], r[15]
        if i in ITEMS:
            items[i] = (*ITEMS[i], 0)
            continue
        if part == 4 and i == 0x7B:
            kind = "Body"
        elif part == 2 and not attack:
            kind = "Shield"
        else:
            kind = KINDS.get(part)
        if not kind:
            raise SystemExit(f"gen_desc: item ${i:02X} has no description")
        stats = ([f"Attack {attack}"] if attack else []) + ([f"Defense {defense}"] if defense else [])
        line = kind + ". " + ", ".join(stats) + "."
        cast = f"In battle: casts {tech_names[CASTS[i]]}." if i in CASTS else None
        items[i] = (line, cast, 0 if cast else r[13])      # no effect: the port lists who can wear it
    techs = {}
    for i, text in TECHS.items():
        cost = rom[at["TechniqueData"] + 8 * i + 5]
        techs[i] = (text, f"Costs {cost} TP.", 0)

    widths = rom[at["VWF_Width"]:at["VWF_Width"] + 256]

    def data(line):
        if not line:
            return b""
        b = encode(line)
        px = sum(widths[c] for c in b)
        if px > LINE_PX:
            raise SystemExit(f"gen_desc: {px} px, over {LINE_PX}: {line}")
        return b

    def table(name, entries, count):
        rows = []
        for i in range(count):
            a, b, who = entries.get(i, (None, None, 0))
            cells = ", ".join('"' + "".join(f"\\{c:03o}" for c in data(t)) + '\\304"' for t in (a, b))
            rows.append(f"    {{ {{ {cells} }}, {who} }},")
        return f"const ClimDesc {name}[{count}] = {{\n" + "\n".join(rows) + "\n};\n"

    def words(text):
        return "".join(f"\\{c:03o}" for c in encode(text)) + "\\304"

    who_word = "".join(f"\\{c:03o}" for c in encode(" can wear it.")) + "\\304"
    comma = "".join(f"\\{c:03o}" for c in encode(", ")) + "\\304"
    def glyph(c):
        try:
            b = encode(c)
        except ValueError:
            return 0
        return b[0] if len(b) == 1 else 0

    ascii_row = ", ".join(str(glyph(chr(c))) for c in range(32, 127))
    record = at["PtrWin_SaveSlots"]
    slot_art = int.from_bytes(rom[record + 2:record + 6], "big")
    out.write_text("/* Generated by tools/gen_desc.py. Never commit. */\n#include \"desc.h\"\n\n"
                   f"const uint32_t clim_desc_items_at = 0x{at['InventoryData']:X};\n"
                   f"const uint32_t clim_desc_techs_at = 0x{at['TechniqueData']:X};\n"
                   f"const uint32_t clim_desc_font_at = 0x{at['VWF_Font']:X};\n"
                   f"const uint32_t clim_desc_width_at = 0x{at['VWF_Width']:X};\n"
                   f"const uint32_t clim_enemy_data_at = 0x{at['EnemyData']:X};\n"
                   f"const uint32_t clim_brain_body_at = 0x{at['loc_6A8C']:X};\n"
                   f"const uint32_t clim_brain_water_at = 0x{at['loc_6A18']:X};\n"
                   f"const uint32_t clim_anim_idle_at = 0x{at['loc_2601A']:X};\n"
                   f"const uint32_t clim_anim_attack_at = 0x{at['loc_26118']:X};\n"
                   f"const uint32_t clim_anim_tech_at = 0x{at['loc_26216']:X};\n"
                   f"const uint32_t clim_anim_effect_at = 0x{at['loc_26314']:X};\n"
                   f"const uint32_t clim_anim_cast_at = 0x{at['loc_26414']:X};\n"
                   + "".join(f"static const char anim_{n.lower()}[] = \"{words(n)}\";\n" for n in ANIMS)
                   + "const char *const clim_anim_names[3] = { "
                   + ", ".join(f"anim_{n.lower()}" for n in ANIMS) + " };\n"
                   f"const char clim_desc_can_wear[] = \"{who_word}\";\n"
                   f"const char clim_desc_comma[] = \"{comma}\";\n\n"
                   + table("clim_item_desc", items, 128) + table("clim_tech_desc", techs, 64)
                   + f"\nconst uint32_t clim_slot_window_art = 0x{slot_art:X};\n"
                   f"const uint8_t clim_ascii_glyph[95] = {{ {ascii_row} }};\n")
