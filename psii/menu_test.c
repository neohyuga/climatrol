/* Launcher pages, with no window. */
#include "menu.h"

#include <stdio.h>
#include <string.h>

static int fails;

static void expect(const char *name, int got, int want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got %d want %d\n", name, got, want);
    fails++;
}

static void facts_of(PsiiMenuFacts *f) {
    memset(f, 0, sizeof *f);
    snprintf(f->rom_shown, sizeof f->rom_shown, "(none)");
    snprintf(f->save_shown, sizeof f->save_shown, "(none)");
    snprintf(f->version, sizeof f->version, "test");
    snprintf(f->config_path, sizeof f->config_path, "/tmp/config.ini");
    snprintf(f->start_why, sizeof f->start_why, "Choose a ROM in Settings, then Game.");
    f->show_fullscreen = 1;
    f->show_opacity = 1;
}

static int row_id(const PsiiMenu *m) {
    if (m->focus < 0) return 0;
    return m->rows[m->focus].id;
}

int main(void) {
    PsiiLauncherCfg cfg;
    PsiiMenuFacts f;
    PsiiMenu m;
    psii_launcher_cfg_default(&cfg);
    facts_of(&f);

    psii_menu_open(&m, &cfg, &f, PSII_PAGE_MAIN, -1);
    expect("start focused", row_id(&m), PSII_ROW_START);
    expect("start disabled", m.rows[m.focus].enabled, 0);
    expect("confirm disabled", psii_menu_activate(&m, &cfg, &f), PSII_ACT_NONE);
    expect("still start", row_id(&m), PSII_ROW_START);
    if (!strstr(m.note, "Choose a ROM")) {
        fprintf(stderr, "FAIL start reason missing\n");
        fails++;
    }

    psii_menu_move(&m, +1);
    expect("mods row", row_id(&m), PSII_ROW_MODS);
    psii_menu_move(&m, +1);
    expect("saves row", row_id(&m), PSII_ROW_SAVES);
    psii_menu_move(&m, +1);
    expect("settings row", row_id(&m), PSII_ROW_SETTINGS);
    expect("open settings", psii_menu_activate(&m, &cfg, &f), PSII_ACT_NONE);
    expect("settings page", m.page, PSII_PAGE_SETTINGS);
    expect("back to main", psii_menu_back(&m, &cfg, &f), PSII_ACT_NONE);
    expect("main again", m.page, PSII_PAGE_MAIN);
    expect("focus settings", row_id(&m), PSII_ROW_SETTINGS);
    expect("back leaves", psii_menu_back(&m, &cfg, &f), PSII_ACT_BACK);

    f.start_ok = 1;
    psii_menu_open(&m, &cfg, &f, PSII_PAGE_MAIN, PSII_ROW_START);
    expect("start", psii_menu_activate(&m, &cfg, &f), PSII_ACT_START);

    psii_menu_open(&m, &cfg, &f, PSII_PAGE_DISPLAY, -1);
    expect("wide off", cfg.widescreen, PSII_WIDE_OFF);
    expect("cycle wide", psii_menu_activate(&m, &cfg, &f), PSII_ACT_APPLY);
    expect("wide 16", cfg.widescreen, PSII_WIDE_16_9);
    expect("cycle wide 2", psii_menu_adjust(&m, &cfg, &f, +1), PSII_ACT_APPLY);
    expect("wide 21", cfg.widescreen, PSII_WIDE_21_9);
    expect("cycle wide back", psii_menu_adjust(&m, &cfg, &f, -1), PSII_ACT_APPLY);
    expect("wide 16 again", cfg.widescreen, PSII_WIDE_16_9);
    psii_menu_move(&m, +1);
    expect("menus row", row_id(&m), PSII_ROW_MODERN);
    expect("menus original", cfg.modern_menus, 0);
    expect("menus modern", psii_menu_activate(&m, &cfg, &f), PSII_ACT_APPLY);
    expect("menus on", cfg.modern_menus, 1);
    psii_menu_activate(&m, &cfg, &f);
    expect("menus off again", cfg.modern_menus, 0);
    psii_menu_move(&m, +1);
    expect("integer row", row_id(&m), PSII_ROW_INTEGER);
    psii_menu_activate(&m, &cfg, &f);
    expect("integer on", cfg.win.integer_scale, 1);
    psii_menu_move(&m, +1);
    psii_menu_activate(&m, &cfg, &f);
    expect("fullscreen on", cfg.win.fullscreen, 1);
    psii_menu_move(&m, +1);
    expect("opacity row", row_id(&m), PSII_ROW_OPACITY);
    expect("opacity was", cfg.win.touch_opacity, 65);
    psii_menu_adjust(&m, &cfg, &f, +1);
    expect("opacity 80", cfg.win.touch_opacity, 80);
    psii_menu_adjust(&m, &cfg, &f, -1);
    expect("opacity 65", cfg.win.touch_opacity, 65);

    psii_menu_open(&m, &cfg, &f, PSII_PAGE_CHEATS, -1);
    for (int i = 0; i < 5; i++) psii_menu_activate(&m, &cfg, &f);
    expect("exp wrapped", cfg.exp_mult, 1);
    psii_menu_move(&m, +1);
    psii_menu_adjust(&m, &cfg, &f, -1);
    expect("mst 8", cfg.mst_mult, 8);
    if (!strstr(m.note, "normal save")) {
        fprintf(stderr, "FAIL cheat note\n");
        fails++;
    }

    f.save_locked = 1;
    psii_menu_open(&m, &cfg, &f, PSII_PAGE_GAME, PSII_ROW_SAVE);
    expect("save locked", m.rows[m.focus].enabled, 0);
    expect("no folder pick", psii_menu_activate(&m, &cfg, &f), PSII_ACT_NONE);
    f.save_locked = 0;
    f.android = 1;
    f.save_exists = 0;
    psii_menu_open(&m, &cfg, &f, PSII_PAGE_GAME, PSII_ROW_EXPORT);
    expect("export disabled", m.rows[m.focus].enabled, 0);

    snprintf(f.copy_note, sizeof f.copy_note, "Copy /old/psii.sram to /new/psii.sram?");
    psii_menu_open(&m, &cfg, &f, PSII_PAGE_COPY, -1);
    expect("copy yes", psii_menu_activate(&m, &cfg, &f), PSII_ACT_COPY_YES);
    psii_menu_open(&m, &cfg, &f, PSII_PAGE_COPY, PSII_ROW_NO);
    expect("copy no", psii_menu_activate(&m, &cfg, &f), PSII_ACT_COPY_NO);
    if (!strstr(m.note, "/old/psii.sram")) {
        fprintf(stderr, "FAIL copy note\n");
        fails++;
    }

    psii_menu_open(&m, &cfg, &f, PSII_PAGE_ABOUT, -1);
    expect("about unfocused", m.focus, -1);
    expect("about confirm", psii_menu_activate(&m, &cfg, &f), PSII_ACT_NONE);
    expect("about back", psii_menu_back(&m, &cfg, &f), PSII_ACT_NONE);
    expect("back on about row", row_id(&m), PSII_ROW_TO_ABOUT);

    psii_menu_open(&m, &cfg, &f, PSII_PAGE_MAIN, PSII_ROW_MODS);
    expect("open mods", psii_menu_activate(&m, &cfg, &f), PSII_ACT_NONE);
    expect("mods page", m.page, PSII_PAGE_MODS);
    expect("music switch", row_id(&m), PSII_ROW_MUSIC_ON);
    expect("music was off", cfg.music_on, 0);
    expect("toggle music", psii_menu_activate(&m, &cfg, &f), PSII_ACT_APPLY);
    expect("music on", cfg.music_on, 1);
    snprintf(f.music_name[0], PSII_MOD_NAME, "town");
    snprintf(f.music_name[1], PSII_MOD_NAME, "battle");
    f.nmusic = 2;
    psii_menu_open(&m, &cfg, &f, PSII_PAGE_MODS, PSII_ROW_MUSIC_PACK);
    expect("pack row", row_id(&m), PSII_ROW_MUSIC_PACK);
    expect("cycle pack", psii_menu_adjust(&m, &cfg, &f, +1), PSII_ACT_APPLY);
    if (strcmp(cfg.music_pack, "town") && strcmp(cfg.music_pack, "battle")) {
        fprintf(stderr, "FAIL pack name %s\n", cfg.music_pack);
        fails++;
    }
    psii_menu_move(&m, +1);
    expect("add music", psii_menu_activate(&m, &cfg, &f), PSII_ACT_PICK_MUSIC);
    psii_menu_move(&m, +1);
    expect("xlat switch", row_id(&m), PSII_ROW_XLAT_ON);
    f.nxlat = 0;
    psii_menu_open(&m, &cfg, &f, PSII_PAGE_MODS, PSII_ROW_XLAT_PACK);
    expect("no patches", m.rows[m.focus].enabled, 0);
    psii_menu_open(&m, &cfg, &f, PSII_PAGE_MODS, PSII_ROW_XLAT_ADD);
    expect("pick translation", psii_menu_activate(&m, &cfg, &f), PSII_ACT_PICK_XLAT);
    expect("back from mods", psii_menu_back(&m, &cfg, &f), PSII_ACT_NONE);
    expect("focus mods", row_id(&m), PSII_ROW_MODS);

    snprintf(f.slot[0].title, sizeof f.slot[0].title, "ROLF  Lv 1  Motavia");
    snprintf(f.slot[0].when, sizeof f.slot[0].when, "2026-12-20 15:04");
    f.slot[0].present = 1;
    f.slot[0].dated = 1;
    f.slot[0].newest = 1;
    snprintf(f.slot[1].title, sizeof f.slot[1].title, "empty");
    psii_menu_open(&m, &cfg, &f, PSII_PAGE_SAVES, -1);
    expect("saves page", m.page, PSII_PAGE_SAVES);
    expect("slot 1", row_id(&m), PSII_ROW_SLOT1);
    expect("newest green", m.rows[m.focus].green, 1);
    if (!strstr(m.rows[m.focus].value, "2026-12-20 15:04") || !strstr(m.rows[m.focus].value, "ROLF")) {
        fprintf(stderr, "FAIL slot text %s\n", m.rows[m.focus].value);
        fails++;
    }
    expect("slot confirm", psii_menu_activate(&m, &cfg, &f), PSII_ACT_NONE);
    if (!strstr(m.note, "green")) {
        fprintf(stderr, "FAIL saves note\n");
        fails++;
    }
    psii_menu_move(&m, +1);
    expect("slot 2 empty", row_id(&m), PSII_ROW_SLOT2);
    if (strcmp(m.rows[m.focus].value, "empty")) {
        fprintf(stderr, "FAIL empty slot %s\n", m.rows[m.focus].value);
        fails++;
    }
    expect("back from saves", psii_menu_back(&m, &cfg, &f), PSII_ACT_NONE);
    expect("focus saves", row_id(&m), PSII_ROW_SAVES);

    if (fails) return 1;
    fprintf(stderr, "menu ok\n");
    return 0;
}
