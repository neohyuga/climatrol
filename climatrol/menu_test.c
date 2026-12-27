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

static void facts_of(ClimMenuFacts *f) {
    memset(f, 0, sizeof *f);
    snprintf(f->rom_shown, sizeof f->rom_shown, "(none)");
    snprintf(f->save_shown, sizeof f->save_shown, "(none)");
    snprintf(f->version, sizeof f->version, "test");
    snprintf(f->start_why, sizeof f->start_why, "Choose a ROM in Settings.");
    f->show_fullscreen = 1;
    f->show_opacity = 1;
}

static int row_id(const ClimMenu *m) {
    if (m->focus < 0) return 0;
    return m->rows[m->focus].id;
}

int main(void) {
    ClimLauncherCfg cfg;
    ClimMenuFacts f;
    ClimMenu m;
    clim_launcher_cfg_default(&cfg);
    facts_of(&f);

    clim_menu_open(&m, &cfg, &f, CLIM_PAGE_MAIN, -1);
    expect("start focused", row_id(&m), CLIM_ROW_START);
    expect("start disabled", m.rows[m.focus].enabled, 0);
    expect("confirm disabled", clim_menu_activate(&m, &cfg, &f), CLIM_ACT_NONE);
    expect("still start", row_id(&m), CLIM_ROW_START);
    if (!strstr(m.note, "Choose a ROM")) {
        fprintf(stderr, "FAIL start reason missing\n");
        fails++;
    }

    clim_menu_move(&m, +1);
    expect("wide row", row_id(&m), CLIM_ROW_WIDE);
    expect("wide default", cfg.widescreen, CLIM_WIDE_16_9);
    expect("cycle wide", clim_menu_activate(&m, &cfg, &f), CLIM_ACT_APPLY);
    expect("wide 21", cfg.widescreen, CLIM_WIDE_21_9);
    expect("cycle wide 2", clim_menu_adjust(&m, &cfg, &f, +1), CLIM_ACT_APPLY);
    expect("wide off", cfg.widescreen, CLIM_WIDE_OFF);
    expect("cycle wide back", clim_menu_adjust(&m, &cfg, &f, -1), CLIM_ACT_APPLY);
    expect("wide 21 again", cfg.widescreen, CLIM_WIDE_21_9);
    clim_menu_move(&m, +1);
    expect("settings row", row_id(&m), CLIM_ROW_SETTINGS);
    expect("open settings", clim_menu_activate(&m, &cfg, &f), CLIM_ACT_NONE);
    expect("settings page", m.page, CLIM_PAGE_SETTINGS);
    expect("rom first", row_id(&m), CLIM_ROW_ROM);
    expect("back to main", clim_menu_back(&m, &cfg, &f), CLIM_ACT_NONE);
    expect("main again", m.page, CLIM_PAGE_MAIN);
    expect("focus settings", row_id(&m), CLIM_ROW_SETTINGS);
    expect("back leaves", clim_menu_back(&m, &cfg, &f), CLIM_ACT_BACK);

    f.start_ok = 1;
    clim_menu_open(&m, &cfg, &f, CLIM_PAGE_MAIN, CLIM_ROW_START);
    expect("start", clim_menu_activate(&m, &cfg, &f), CLIM_ACT_START);

    clim_menu_open(&m, &cfg, &f, CLIM_PAGE_SETTINGS, CLIM_ROW_MUSIC);
    expect("no packs", m.rows[m.focus].enabled, 0);
    snprintf(f.music_name[0], CLIM_MOD_NAME, "town");
    snprintf(f.music_name[1], CLIM_MOD_NAME, "battle");
    f.nmusic = 2;
    clim_menu_open(&m, &cfg, &f, CLIM_PAGE_SETTINGS, CLIM_ROW_MUSIC);
    expect("music off", cfg.music_on, 0);
    expect("first pack", clim_menu_activate(&m, &cfg, &f), CLIM_ACT_APPLY);
    expect("music on", cfg.music_on && !strcmp(cfg.music_pack, "town"), 1);
    clim_menu_adjust(&m, &cfg, &f, +1);
    expect("second pack", cfg.music_on && !strcmp(cfg.music_pack, "battle"), 1);
    clim_menu_adjust(&m, &cfg, &f, +1);
    expect("off again", cfg.music_on, 0);
    clim_menu_adjust(&m, &cfg, &f, -1);
    expect("back to last", cfg.music_on && !strcmp(cfg.music_pack, "battle"), 1);
    clim_menu_move(&m, +1);
    expect("add music", clim_menu_activate(&m, &cfg, &f), CLIM_ACT_PICK_MUSIC);
    clim_menu_move(&m, +1);
    expect("convert music", clim_menu_activate(&m, &cfg, &f), CLIM_ACT_CONVERT_MUSIC);
    clim_menu_move(&m, +1);
    expect("battle detail row", row_id(&m), CLIM_ROW_BATTLE_DETAIL);
    expect("battle detail off by default", cfg.battle_detail, 0);
    clim_menu_activate(&m, &cfg, &f);
    expect("battle detail on", cfg.battle_detail, 1);
    clim_menu_adjust(&m, &cfg, &f, +1);
    expect("battle detail off again", cfg.battle_detail, 0);
    clim_menu_move(&m, +1);
    expect("integer row", row_id(&m), CLIM_ROW_INTEGER);
    clim_menu_activate(&m, &cfg, &f);
    expect("integer on", cfg.win.integer_scale, 1);
    clim_menu_move(&m, +1);
    clim_menu_activate(&m, &cfg, &f);
    expect("fullscreen on", cfg.win.fullscreen, 1);
    clim_menu_move(&m, +1);
    expect("opacity row", row_id(&m), CLIM_ROW_OPACITY);
    expect("opacity was", cfg.win.touch_opacity, 65);
    clim_menu_adjust(&m, &cfg, &f, +1);
    expect("opacity 80", cfg.win.touch_opacity, 80);
    clim_menu_adjust(&m, &cfg, &f, -1);
    expect("opacity 65", cfg.win.touch_opacity, 65);
    clim_menu_move(&m, +1);
    expect("info rows skipped", row_id(&m), CLIM_ROW_ROM);

    f.save_locked = 1;
    clim_menu_open(&m, &cfg, &f, CLIM_PAGE_SETTINGS, CLIM_ROW_SAVE);
    expect("save locked", m.rows[m.focus].enabled, 0);
    expect("no folder pick", clim_menu_activate(&m, &cfg, &f), CLIM_ACT_NONE);
    f.save_locked = 0;
    f.android = 1;
    f.save_exists = 0;
    clim_menu_open(&m, &cfg, &f, CLIM_PAGE_SETTINGS, CLIM_ROW_EXPORT);
    expect("export disabled", m.rows[m.focus].enabled, 0);
    f.show_fullscreen = 0;
    f.save_exists = 1;
    clim_menu_open(&m, &cfg, &f, CLIM_PAGE_SETTINGS, -1);
    expect("android rows fit", m.rows[m.nrows - 1].info && !strcmp(m.rows[m.nrows - 1].value, "FlamePurge"), 1);
    f.android = 0;
    f.show_fullscreen = 1;
    f.save_exists = 1;
    clim_menu_open(&m, &cfg, &f, CLIM_PAGE_SETTINGS, -1);
    expect("desktop rows fit", !strcmp(m.rows[m.nrows - 1].value, "FlamePurge"), 1);

    snprintf(f.copy_note, sizeof f.copy_note, "Copy /old/climatrol.sram to /new/climatrol.sram?");
    clim_menu_open(&m, &cfg, &f, CLIM_PAGE_COPY, -1);
    expect("copy yes", clim_menu_activate(&m, &cfg, &f), CLIM_ACT_COPY_YES);
    clim_menu_open(&m, &cfg, &f, CLIM_PAGE_COPY, CLIM_ROW_NO);
    expect("copy no", clim_menu_activate(&m, &cfg, &f), CLIM_ACT_COPY_NO);
    if (!strstr(m.note, "/old/climatrol.sram")) {
        fprintf(stderr, "FAIL copy note\n");
        fails++;
    }

    if (fails) return 1;
    fprintf(stderr, "menu ok\n");
    return 0;
}
