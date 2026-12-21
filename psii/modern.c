#include "modern.h"
#include "m68k.h"

#include <stdio.h>
#include <string.h>

/* Window_draw_cache ($DF00) is 16 bytes a window; the id is the last word. The cursor is the byte at $DE50.
 * Party, items, and techniques are the live RAM the menu windows already filled. Names and prices are charset
 * indexes in the ROM (InventoryData $12D68, TechniqueData $13568, StoreEquipItemArray $1160E, EnemyNames $1779E). */
#define OPENED_ADDR  0xDE04u
#define CURSOR_ADDR  0xDE50u
#define CACHE_ADDR   0xDF00u
#define SCREEN_ADDR  0xF600u
#define SELECT_ADDR  0xDED0u   /* title: 0 new, 1 continue, 2 erase */
#define CHOICE_ADDR  0xDE80u   /* field menu: 0 ITEM .. 4 EQP, once a section is open */
#define CHAR_ADDR    0xDE60u
#define ITEM_ADDR    0xDE68u
#define TECH_ADDR    0xDE66u
#define TECH_PAGE    0xDEECu   /* battle technique list, added to the character's battle techs */
#define SHOP_MAX     0xF764u   /* cursor max, so the count is this plus one */
#define SHOP_INDEX   0xF766u
#define PLANET_ADDR  0xC658u
#define MONEY_ADDR   0xC620u
#define PARTY_N      0xC600u
#define PARTY_ID     0xC608u
#define NAMES_ADDR   0xC660u
#define STATS_ADDR   0xC000u
#define TECH_RAM     0xC800u   /* 32 bytes a character: 16 map techs, then 16 battle techs */
#define ENEMY_1      0xCB12u
#define ENEMY_2      0xCB16u

#define INV_ROM      0x12D68u
#define TECH_ROM     0x13568u
#define SHOP_ROM     0x1160Eu
#define ENEMY_ROM    0x1779Eu
#define MAGIC_CAP    0x29      /* ItemID_MagicCap. CheckIfDoublePrice doubles a price for this on Dezolis. */

static int on;
static float shown;
static int kind;
static PsiiModernSlots slots;
static PsiiModernList list;
static uint8_t tap_q[16];
static int tap_n, tap_i;

void psii_modern_set(int v) {
    on = v ? 1 : 0;
    shown = 0.f;
    kind = PSII_MODERN_NONE;
    tap_n = tap_i = 0;
    memset(&slots, 0, sizeof slots);
    memset(&list, 0, sizeof list);
}

int psii_modern_on(void) { return on; }
float psii_modern_shown(void) { return shown; }
static PsiiModernSlots overlay;
static int overlay_on;

void psii_modern_overlay_slots(const PsiiModernSlots *s) {
    overlay_on = s != NULL;
    if (s) overlay = *s;
}

const PsiiModernSlots *psii_modern_slots(void) { return overlay_on ? &overlay : &slots; }
const PsiiModernList *psii_modern_list(void) { return &list; }

void psii_modern_slot_tap(int card) {
    if (!on || !slots.active || card < 0 || card > 3) return;
    tap_n = psii_modern_slot_queue(slots.selected, card, tap_q, (int)sizeof tap_q);
    tap_i = 0;
}

uint8_t psii_modern_slot_pad(void) {
    if (!on || !slots.active) {
        tap_n = tap_i = 0;
        return 0;
    }
    if (tap_i >= tap_n) return 0;
    return tap_q[tap_i++];
}

static unsigned word_at(unsigned addr) {
    return (unsigned)m68k_ram[addr] << 8 | m68k_ram[addr + 1];
}

static int sword(unsigned addr) {
    int v = (int)word_at(addr);
    return v & 0x8000 ? v - 0x10000 : v;
}

static unsigned long_at(unsigned addr) {
    return (unsigned)m68k_ram[addr] << 24 | (unsigned)m68k_ram[addr + 1] << 16 |
           (unsigned)m68k_ram[addr + 2] << 8 | m68k_ram[addr + 3];
}

static int cursor(void) { return m68k_ram[CURSOR_ADDR]; }

static int char_id(void) {
    int id = sword(CHAR_ADDR);
    if (id < 0 || id > 7) id = 0;
    return id;
}

static unsigned stat_at(int id, unsigned off) {
    return STATS_ADDR + (unsigned)id * 64u + off;
}

static int party_count(void) {
    int n = sword(PARTY_N) + 1;
    if (n < 1) n = 1;
    if (n > 4) n = 4;
    return n;
}

static int party_id(int i) {
    int id = sword(PARTY_ID + (unsigned)i * 2u);
    if (id < 0 || id > 7) id = 0;
    return id;
}

static void rom_text(unsigned addr, int n, char *dst, size_t cap) {
    size_t k = 0;
    if (!m68k_rom || addr + (unsigned)n > m68k_rom_size) {
        if (cap) dst[0] = 0;
        return;
    }
    for (int i = 0; i < n && k + 1 < cap; i++) {
        unsigned c = m68k_rom[addr + (unsigned)i];
        if (c == 0xC4) break;
        int ch = psii_glyph_char(c);
        if (ch == 0) break;
        dst[k++] = (char)ch;
    }
    while (k > 0 && dst[k - 1] == ' ') k--;
    dst[k] = 0;
}

static void name_of(int id, char *dst, size_t n) {
    if (id < 0 || id > 7) id = 0;
    size_t k = 0;
    const uint8_t *p = m68k_ram + NAMES_ADDR + (unsigned)id * 4u;
    for (int i = 0; i < 4 && k + 1 < n; i++) {
        unsigned c = p[i];
        if (c == 0 || c == 0xC4) break;
        int ch = psii_glyph_char(c);
        if (ch <= 32) break;
        dst[k++] = (char)ch;
    }
    dst[k] = 0;
    if (!dst[0] && n) snprintf(dst, n, "—");
}

static void item_name(unsigned id, char *dst, size_t n) {
    rom_text(INV_ROM + (id & 0x7Fu) * 16u, 10, dst, n);
    if (!dst[0] && n) snprintf(dst, n, "—");
}

static void tech_name(unsigned id, char *dst, size_t n) {
    rom_text(TECH_ROM + (id & 0x3Fu) * 8u, 5, dst, n);
    if (!dst[0] && n) snprintf(dst, n, "—");
}

static int tech_tp(unsigned id) {
    unsigned a = TECH_ROM + (id & 0x3Fu) * 8u + 5u;
    if (!m68k_rom || a >= m68k_rom_size) return 0;
    return m68k_rom[a];
}

static int item_price(unsigned id) {
    unsigned a = INV_ROM + (id & 0x7Fu) * 16u + 10u;
    if (!m68k_rom || a + 1 >= m68k_rom_size) return 0;
    int price = (m68k_rom[a] << 8) | m68k_rom[a + 1];
    if (word_at(PLANET_ADDR) != 0 && m68k_ram[STATS_ADDR + 0x20] == MAGIC_CAP) price *= 2;
    return price;
}

static void begin(const char *title) {
    list.rows = 0;
    list.selected = -1;
    list.horizontal = 0;
    list.money[0] = 0;
    list.hint[0] = 0;
    snprintf(list.title, sizeof list.title, "%s", title ? title : "");
}

static void add_row(const char *left, const char *right, int mark) {
    if (list.rows >= PSII_MODERN_ROWS) return;
    PsiiModernRow *r = &list.row[list.rows++];
    snprintf(r->left, sizeof r->left, "%s", left ? left : "");
    snprintf(r->right, sizeof r->right, "%s", right ? right : "");
    r->mark = mark ? 1 : 0;
}

static void select_cursor(void) {
    int c = cursor();
    list.selected = c >= 0 && c < list.rows ? c : -1;
}

static void set_money(void) {
    snprintf(list.money, sizeof list.money, "%u meseta", long_at(MONEY_ADDR));
}

static void hint_vitals(int id) {
    snprintf(list.hint, sizeof list.hint, "HP %d/%d    TP %d/%d",
             sword(stat_at(id, 2)), sword(stat_at(id, 4)),
             sword(stat_at(id, 6)), sword(stat_at(id, 8)));
}

static const char *section_name(unsigned choice) {
    static const char *const names[] = {"Items", "State", "Tech", "Strength", "Equip"};
    if (choice > 4) choice = 0;
    return names[choice];
}

static void fill_party(const char *title) {
    begin(title);
    int n = party_count();
    for (int i = 0; i < n; i++) {
        char nm[16];
        name_of(party_id(i), nm, sizeof nm);
        add_row(nm, "", 0);
    }
    select_cursor();
}

static void fill_items(int page2) {
    int id = char_id();
    int n = m68k_ram[stat_at(id, 0x27)];
    if (n > 16) n = 16;
    int start = page2 ? 8 : 0;
    begin("Items");
    hint_vitals(id);
    for (int i = start; i < n && i < start + 8; i++) {
        int raw = m68k_ram[stat_at(id, 0x28) + (unsigned)i];
        char nm[32];
        item_name((unsigned)raw, nm, sizeof nm);
        add_row(nm, (raw & 0x80) ? "E" : "", raw & 0x80);
    }
    if (!page2 && n > 8) add_row("Next", "", 0);
    if (!list.rows) add_row("Nothing", "", 0);
    select_cursor();
}

static void fill_techs(int battle, int page2) {
    int id = char_id();
    int count = m68k_ram[stat_at(id, battle ? 0x25 : 0x26)] & 0x1F;
    int start = page2 ? 8 : 0;
    if (battle) {
        int page = sword(TECH_PAGE);
        if (page < 0) page = 0;
        if (page > count) page = count;
        start = page;
    }
    begin("Tech");
    hint_vitals(id);
    unsigned base = TECH_RAM + (unsigned)id * 32u + (battle ? 16u : 0u);
    for (int i = start; i < count && i < start + 8; i++) {
        unsigned tid = m68k_ram[base + (unsigned)i] & 0x3F;
        char nm[24], tp[16];
        tech_name(tid, nm, sizeof nm);
        snprintf(tp, sizeof tp, "%d TP", tech_tp(tid));
        add_row(nm, tp, 0);
    }
    if (!battle && !page2 && count > 8) add_row("Next", "", 0);
    if (!list.rows) add_row("None", "", 0);
    select_cursor();
}

static void fill_full_techs(unsigned id_top) {
    int id = char_id();
    begin("Techniques");
    hint_vitals(id);
    int map_rows = 0;
    for (int battle = 0; battle < 2; battle++) {
        int count = m68k_ram[stat_at(id, battle ? 0x25 : 0x26)] & 0x1F;
        unsigned base = TECH_RAM + (unsigned)id * 32u + (battle ? 16u : 0u);
        for (int i = 0; i < count; i++) {
            unsigned tid = m68k_ram[base + (unsigned)i] & 0x3F;
            char nm[24], tp[16];
            tech_name(tid, nm, sizeof nm);
            snprintf(tp, sizeof tp, "%d TP", tech_tp(tid));
            add_row(nm, tp, 0);
            if (!battle) map_rows = list.rows;
        }
    }
    if (!list.rows) add_row("None", "", 0);
    if (id_top == 0x1E) {
        int c = cursor();
        int at = map_rows + c;
        list.selected = at >= 0 && at < list.rows ? at : -1;
    }
}

static void fill_stats(void) {
    int id = char_id();
    char nm[16];
    name_of(id, nm, sizeof nm);
    begin(nm);
    snprintf(list.hint, sizeof list.hint, "Strength");
    char buf[24];
    snprintf(buf, sizeof buf, "%d/%d", sword(stat_at(id, 2)), sword(stat_at(id, 4)));
    add_row("HP", buf, 0);
    snprintf(buf, sizeof buf, "%d/%d", sword(stat_at(id, 6)), sword(stat_at(id, 8)));
    add_row("TP", buf, 0);
    snprintf(buf, sizeof buf, "%d", sword(stat_at(id, 0x0A)));
    add_row("Level", buf, 0);
    snprintf(buf, sizeof buf, "%u", long_at(stat_at(id, 0x0C)));
    add_row("EXP", buf, 0);
    static const struct { unsigned off; const char *name; } stats[] = {
        {0x1A, "Attack"}, {0x1E, "Defense"}, {0x10, "Strength"}, {0x12, "Mental"},
        {0x14, "Agility"}, {0x16, "Luck"}, {0x18, "Dexterity"}
    };
    for (unsigned i = 0; i < sizeof stats / sizeof stats[0]; i++) {
        snprintf(buf, sizeof buf, "%d", sword(stat_at(id, stats[i].off)));
        add_row(stats[i].name, buf, 0);
    }
}

static void fill_state(void) {
    begin("State");
    set_money();
    int n = party_count();
    for (int i = 0; i < n; i++) {
        int id = party_id(i);
        char nm[16], right[24];
        name_of(id, nm, sizeof nm);
        snprintf(right, sizeof right, "HP %d", sword(stat_at(id, 2)));
        add_row(nm, right, 0);
    }
}

static void fill_equip_slots(void) {
    int id = char_id();
    begin("Equip");
    hint_vitals(id);
    static const char *const where[] = {"Head", "Right", "Left", "Body", "Feet"};
    for (int i = 0; i < 5; i++) {
        char nm[32];
        item_name(m68k_ram[stat_at(id, 0x20) + (unsigned)i], nm, sizeof nm);
        add_row(where[i], nm, 0);
    }
    select_cursor();
}

static void fill_shop_items(void) {
    begin("Shop");
    set_money();
    int n = sword(SHOP_MAX) + 1;
    if (n < 1) n = 1;
    if (n > 6) n = 6;
    unsigned shop = word_at(SHOP_INDEX);
    for (int i = 0; i < n; i++) {
        unsigned a = SHOP_ROM + shop * 6u + (unsigned)i;
        unsigned iid = (m68k_rom && a < m68k_rom_size) ? m68k_rom[a] : 0;
        char nm[32], price[16];
        item_name(iid, nm, sizeof nm);
        snprintf(price, sizeof price, "%d", item_price(iid));
        add_row(nm, price, 0);
    }
    select_cursor();
}

static void fill_enemies(void) {
    begin("Target");
    unsigned ids[2] = {word_at(ENEMY_1), word_at(ENEMY_2)};
    for (int i = 0; i < 2; i++) {
        char nm[24];
        rom_text(ENEMY_ROM + ids[i] * 10u, 10, nm, sizeof nm);
        if (!nm[0]) snprintf(nm, sizeof nm, "—");
        add_row(nm, "", 0);
    }
    select_cursor();
}

static void fill_one_named(const char *title, unsigned which_rom_kind) {
    begin(title);
    char nm[32], extra[16];
    extra[0] = 0;
    if (which_rom_kind == 1) {
        unsigned id = m68k_ram[ITEM_ADDR];
        item_name(id, nm, sizeof nm);
    } else {
        unsigned id = m68k_ram[TECH_ADDR] & 0x3F;
        tech_name(id, nm, sizeof nm);
        snprintf(extra, sizeof extra, "%d TP", tech_tp(id));
    }
    add_row(nm, extra, 0);
}

static void fill_fixed(const char *title, const char *const *rows, int n) {
    begin(title);
    for (int i = 0; i < n; i++) add_row(rows[i], "", 0);
    select_cursor();
}

static void fill_list(int k, unsigned id) {
    static const char *const main_rows[] = {"Item", "State", "Tech", "Strength", "Equip"};
    static const char *const act_rows[] = {"Use", "Give", "Toss"};
    static const char *const order_rows[] = {"State", "Order"};
    static const char *const hand_rows[] = {"Right", "Left"};
    static const char *const fight_rows[] = {"Fight", "Strategy"};
    static const char *const plan_rows[] = {"Order", "Run"};
    static const char *const cmd_rows[] = {"Attack", "Tech", "Item", "Defend"};
    static const char *const buy_rows[] = {"Buy", "Sell"};
    static const char *const heal_rows[] = {"Heal", "Cure"};

    switch (id) {
    case 0x01: fill_fixed("Menu", main_rows, 5); break;
    case 0x02: fill_party(section_name(word_at(CHOICE_ADDR))); break;
    case 0x03: fill_items(0); break;
    case 0x04: fill_items(1); break;
    case 0x05: fill_fixed("Item", act_rows, 3); break;
    case 0x06: fill_party("Give"); break;
    case 0x07: fill_state(); snprintf(list.title, sizeof list.title, "Party"); break;
    case 0x0A: fill_fixed("State", order_rows, 2); break;
    case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F: fill_state(); break;
    case 0x10: case 0x11: fill_party("Order"); break;
    case 0x12: fill_techs(0, 0); break;
    case 0x13: fill_techs(0, 1); break;
    case 0x14: case 0x15: case 0x16: case 0x17: case 0x5A: fill_stats(); break;
    case 0x18: {
        int cid = char_id();
        begin("Equip");
        char buf[16];
        snprintf(buf, sizeof buf, "%d", sword(stat_at(cid, 0x14))); add_row("Agility", buf, 0);
        snprintf(buf, sizeof buf, "%d", sword(stat_at(cid, 0x1C))); add_row("Attack", buf, 0);
        snprintf(buf, sizeof buf, "%d", sword(stat_at(cid, 0x1E))); add_row("Defense", buf, 0);
        break;
    }
    case 0x19: fill_equip_slots(); break;
    case 0x1A: fill_items(0); snprintf(list.title, sizeof list.title, "Equip"); break;
    case 0x1B: fill_items(1); snprintf(list.title, sizeof list.title, "Equip"); break;
    case 0x1D: case 0x1E: fill_full_techs(id); break;
    case 0x39: fill_fixed("Hand", hand_rows, 2); break;
    case 0x3A: fill_party(section_name(word_at(CHOICE_ADDR))); break;
    case 0x60: fill_fixed("Battle", fight_rows, 2); break;
    case 0x61: fill_fixed("Battle", plan_rows, 2); break;
    case 0x63: {
        int cid = char_id();
        char nm[16];
        name_of(cid, nm, sizeof nm);
        fill_fixed(nm, cmd_rows, 4);
        hint_vitals(cid);
        list.horizontal = 1;
        break;
    }
    case 0x64: fill_enemies(); break;
    case 0x66: fill_techs(1, 0); break;
    case 0x67: fill_items(0); snprintf(list.title, sizeof list.title, "Item"); break;
    case 0x68: fill_one_named("Item", 1); break;
    case 0x69: fill_one_named("Tech", 0); break;
    case 0x22: fill_fixed("Shop", buy_rows, 2); set_money(); break;
    case 0x23: begin("Shop"); set_money(); break;
    case 0x27: fill_fixed("Clinic", heal_rows, 2); set_money(); break;
    case 0x28: fill_shop_items(); break;
    case 0x5B: fill_party("Choose"); break;
    default:
        begin(k == PSII_MODERN_BATTLE ? "Battle" : k == PSII_MODERN_SHOP ? "Shop" : "Menu");
        break;
    }
    (void)k;
}

static void fill_slots(void) {
    psii_slots_cards(bus_sram, slots.card);
    int sel = cursor();
    slots.selected = sel < 0 ? 0 : sel & 3;
    slots.purpose = psii_modern_purpose(m68k_ram[SCREEN_ADDR], word_at(SELECT_ADDR));
    slots.saving = slots.purpose == 1;
}

static void publish(int kind_now) {
    slots.shown = kind == PSII_MODERN_SLOTS ? shown : 0.f;
    list.shown = (kind == PSII_MODERN_FIELD || kind == PSII_MODERN_BATTLE || kind == PSII_MODERN_SHOP) ? shown : 0.f;
    list.kind = kind;
    slots.active = kind_now == PSII_MODERN_SLOTS;
    list.active = kind_now == PSII_MODERN_FIELD || kind_now == PSII_MODERN_BATTLE || kind_now == PSII_MODERN_SHOP;
}

void psii_modern_update(void) {
    if (!on) return;
    unsigned opened = word_at(OPENED_ADDR) & 0xF;
    unsigned ids[16];
    for (unsigned i = 0; i < opened; i++)
        ids[i] = word_at(CACHE_ADDR + i * 16u + 14u);
    unsigned chosen = 0;
    int kind_now = psii_modern_pick(opened, ids, &chosen);
    if (kind_now) {
        shown += 0.25f;
        if (shown > 1.f) shown = 1.f;
        kind = kind_now;
        if (kind_now == PSII_MODERN_SLOTS) fill_slots();
        else fill_list(kind_now, chosen);
    } else {
        shown -= 0.25f;
        if (shown < 0.f) shown = 0.f;
        if (shown == 0.f) kind = PSII_MODERN_NONE;
    }
    publish(kind_now);
}
