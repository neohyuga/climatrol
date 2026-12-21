#include "menu.h"

#include <stdio.h>
#include <string.h>

static void text(char *dst, size_t n, const char *s) {
    if (!s) s = "";
    snprintf(dst, n, "%s", s);
}

static void add_row(PsiiMenu *m, int id, const char *label, const char *value, int enabled, int info) {
    if (m->nrows >= PSII_MENU_ROWS) return;
    PsiiMenuRow *r = &m->rows[m->nrows++];
    memset(r, 0, sizeof *r);
    r->id = id;
    text(r->label, sizeof r->label, label);
    text(r->value, sizeof r->value, value);
    r->enabled = enabled;
    r->info = info;
}

static int find_id(const PsiiMenu *m, int id) {
    for (int i = 0; i < m->nrows; i++)
        if (m->rows[i].id == id && !m->rows[i].info) return i;
    return -1;
}

static int first_selectable(const PsiiMenu *m) {
    for (int i = 0; i < m->nrows; i++)
        if (!m->rows[i].info) return i;
    return -1;
}

static const int k_mult[] = {1, 2, 3, 4, 8};
static const int k_opacity[] = {0, 25, 50, 65, 80, 100};
static const int k_wide[] = {PSII_WIDE_OFF, PSII_WIDE_16_9, PSII_WIDE_21_9};

static void cycle_pack(char *dst, size_t n, const char names[][PSII_MOD_NAME], int count, int dir) {
    if (count <= 0) return;
    int i = 0;
    for (; i < count; i++)
        if (!strcmp(names[i], dst)) break;
    if (i == count) i = dir < 0 ? 0 : -1;
    int next = dir < 0 ? (i + count - 1) % count : (i + 1) % count;
    snprintf(dst, n, "%s", names[next]);
}

static int cycle_list(const int *v, int n, int cur, int dir) {
    int i;
    for (i = 0; i < n; i++)
        if (v[i] == cur) break;
    if (i == n) return dir < 0 ? v[n - 1] : v[0];
    if (dir < 0) return v[(i + n - 1) % n];
    return v[(i + 1) % n];
}

static void mult_text(char *dst, size_t n, int mult) {
    if (!psii_mult_ok(mult)) mult = 1;
    snprintf(dst, n, "%dx", mult);
}

static void rebuild_at(PsiiMenu *m, const PsiiLauncherCfg *cfg, const PsiiMenuFacts *f, int focus_id) {
    int page = m->page;
    psii_menu_open(m, cfg, f, page, focus_id);
}

void psii_menu_open(PsiiMenu *m, const PsiiLauncherCfg *cfg, const PsiiMenuFacts *f,
                    int page, int focus_id) {
    memset(m, 0, sizeof *m);
    m->page = page;
    m->focus = -1;
    if (!cfg || !f) return;
    if (page == PSII_PAGE_MAIN) {
        text(m->title, sizeof m->title, "Phantasy Star II");
        add_row(m, PSII_ROW_START, "Start game", f->start_ok ? "Ready" : "Not ready", f->start_ok, 0);
        add_row(m, PSII_ROW_MODS, "Mods", "", 1, 0);
        add_row(m, PSII_ROW_SAVES, "Saves", "", 1, 0);
        add_row(m, PSII_ROW_SETTINGS, "Settings", "", 1, 0);
        add_row(m, PSII_ROW_QUIT, "Quit", "", 1, 0);
        if (!f->start_ok) text(m->note, sizeof m->note, f->start_why);
    } else if (page == PSII_PAGE_SETTINGS) {
        text(m->title, sizeof m->title, "Settings");
        add_row(m, PSII_ROW_TO_GAME, "Game", "", 1, 0);
        add_row(m, PSII_ROW_TO_DISPLAY, "Display", "", 1, 0);
        add_row(m, PSII_ROW_TO_CHEATS, "Cheats", "", 1, 0);
        add_row(m, PSII_ROW_TO_ABOUT, "About", "", 1, 0);
    } else if (page == PSII_PAGE_GAME) {
        text(m->title, sizeof m->title, "Game");
        add_row(m, PSII_ROW_ROM, "ROM", f->rom_shown, 1, 0);
        {
            int can_pick = !f->save_locked && !f->android && !f->no_dialogs;
            add_row(m, PSII_ROW_SAVE, can_pick ? "Save folder" : "Save file",
                    f->save_shown, can_pick, 0);
        }
        if (f->android)
            add_row(m, PSII_ROW_EXPORT, "Copy save", f->save_exists ? "" : "No save yet",
                    f->save_exists, 0);
        if (f->status[0]) text(m->note, sizeof m->note, f->status);
        else if (!f->start_ok) text(m->note, sizeof m->note, f->start_why);
        else if (f->android)
            text(m->note, sizeof m->note, "The save stays in this app's files folder.");
        else if (f->save_locked)
            text(m->note, sizeof m->note, "This run uses the save path from the command line.");
    } else if (page == PSII_PAGE_DISPLAY) {
        char wide[16], opacity[16];
        text(m->title, sizeof m->title, "Display");
        text(wide, sizeof wide, psii_wide_name(cfg->widescreen));
        if (!wide[0]) text(wide, sizeof wide, "off");
        add_row(m, PSII_ROW_WIDE, "Widescreen", wide, 1, 0);
        add_row(m, PSII_ROW_MODERN, "Menus", cfg->modern_menus ? "Modern" : "Original", 1, 0);
        add_row(m, PSII_ROW_INTEGER, "Integer scale", cfg->win.integer_scale ? "On" : "Off", 1, 0);
        if (f->show_fullscreen)
            add_row(m, PSII_ROW_FULL, "Fullscreen", cfg->win.fullscreen ? "On" : "Off", 1, 0);
        if (f->show_opacity) {
            int o = cfg->win.touch_opacity;
            if (o < 0) o = 0;
            if (o > 100) o = 100;
            snprintf(opacity, sizeof opacity, "%d%%", o);
            add_row(m, PSII_ROW_OPACITY, "Touch opacity", opacity, 1, 0);
        }
    } else if (page == PSII_PAGE_CHEATS) {
        char exp[16], mst[16];
        text(m->title, sizeof m->title, "Cheats");
        mult_text(exp, sizeof exp, cfg->exp_mult);
        mult_text(mst, sizeof mst, cfg->mst_mult);
        add_row(m, PSII_ROW_EXP, "EXP multiplier", exp, 1, 0);
        add_row(m, PSII_ROW_MST, "MST multiplier", mst, 1, 0);
        text(m->note, sizeof m->note,
             "Cheats only change the EXP and meseta a won battle gives. "
             "A save made with a cheat on is a normal save.");
    } else if (page == PSII_PAGE_ABOUT) {
        text(m->title, sizeof m->title, "About");
        add_row(m, 0, "Version", f->version, 1, 1);
        add_row(m, 0, "Font", "Noto Sans (OFL)", 1, 1);
        add_row(m, 0, "Text", "stb_truetype", 1, 1);
        add_row(m, 0, "Config", f->config_path, 1, 1);
        add_row(m, 0, "Save", f->save_shown, 1, 1);
    } else if (page == PSII_PAGE_COPY) {
        text(m->title, sizeof m->title, "Copy save?");
        add_row(m, PSII_ROW_YES, "Yes, copy it", "", 1, 0);
        add_row(m, PSII_ROW_NO, "No, start without it", "", 1, 0);
        text(m->note, sizeof m->note, f->copy_note);
    } else if (page == PSII_PAGE_MODS) {
        text(m->title, sizeof m->title, "Mods");
        add_row(m, 0, "Music", "", 1, 1);
        add_row(m, PSII_ROW_MUSIC_ON, "Music", cfg->music_on ? "On" : "Off", 1, 0);
        {
            int can = f->nmusic > 0;
            const char *shown = cfg->music_pack[0] ? cfg->music_pack : "(none)";
            add_row(m, PSII_ROW_MUSIC_PACK, "Pack", can ? shown : "(none)", can, 0);
        }
        if (!f->no_dialogs) add_row(m, PSII_ROW_MUSIC_ADD, "Add from file...", "", 1, 0);
        add_row(m, 0, "Translations", "", 1, 1);
        add_row(m, PSII_ROW_XLAT_ON, "Translation", cfg->xlat_on ? "On" : "Off", 1, 0);
        {
            int can = f->nxlat > 0;
            const char *shown = cfg->xlat_patch[0] ? cfg->xlat_patch : "(none)";
            add_row(m, PSII_ROW_XLAT_PACK, "Patch", can ? shown : "(none)", can, 0);
        }
        if (!f->no_dialogs) add_row(m, PSII_ROW_XLAT_ADD, "Add translation...", "", 1, 0);
        if (f->status[0]) text(m->note, sizeof m->note, f->status);
        else if (f->no_dialogs)
            text(m->note, sizeof m->note, "Copy packs onto the SD card: switch/psii/mods/music/<name>/ holds WAVs, switch/psii/mods/xlat/ holds .ips or .bps.");
        else text(m->note, sizeof m->note,
                  "Name song files by id, such as 81.wav. PSII_MUSIC_LOG=1 prints each song.");
    } else if (page == PSII_PAGE_SAVES) {
        text(m->title, sizeof m->title, "Saves");
        for (int i = 0; i < 4; i++) {
            char label[16], value[160];
            const PsiiSlotView *s = &f->slot[i];
            snprintf(label, sizeof label, "Slot %d", i + 1);
            if (!s->present) snprintf(value, sizeof value, "empty");
            else snprintf(value, sizeof value, "%s  %s", s->title, s->when[0] ? s->when : "unknown");
            add_row(m, PSII_ROW_SLOT1 + i, label, value, 1, 0);
            m->rows[m->nrows - 1].green = s->newest;
        }
        text(m->note, sizeof m->note,
             "The newest save is green. A date appears after that slot changes.");
    }
    if (focus_id > 0) m->focus = find_id(m, focus_id);
    if (m->focus < 0) m->focus = first_selectable(m);
}

void psii_menu_move(PsiiMenu *m, int dir) {
    if (!m || m->focus < 0 || dir == 0) return;
    int n = m->nrows;
    if (n <= 0) return;
    int i = m->focus;
    for (int step = 0; step < n; step++) {
        i = (i + (dir < 0 ? n - 1 : 1)) % n;
        if (!m->rows[i].info) {
            m->focus = i;
            return;
        }
    }
}

static int focused(const PsiiMenu *m) {
    if (!m || m->focus < 0 || m->focus >= m->nrows) return 0;
    return m->rows[m->focus].id;
}

static int apply_cycle(PsiiMenu *m, PsiiLauncherCfg *cfg, const PsiiMenuFacts *f, int dir) {
    int id = focused(m);
    if (id == PSII_ROW_WIDE)
        cfg->widescreen = cycle_list(k_wide, 3, cfg->widescreen, dir);
    else if (id == PSII_ROW_MODERN)
        cfg->modern_menus = cfg->modern_menus ? 0 : 1;
    else if (id == PSII_ROW_INTEGER)
        cfg->win.integer_scale = cfg->win.integer_scale ? 0 : 1;
    else if (id == PSII_ROW_FULL)
        cfg->win.fullscreen = cfg->win.fullscreen ? 0 : 1;
    else if (id == PSII_ROW_OPACITY)
        cfg->win.touch_opacity = cycle_list(k_opacity, 6, cfg->win.touch_opacity, dir);
    else if (id == PSII_ROW_EXP)
        cfg->exp_mult = cycle_list(k_mult, 5, cfg->exp_mult, dir);
    else if (id == PSII_ROW_MST)
        cfg->mst_mult = cycle_list(k_mult, 5, cfg->mst_mult, dir);
    else if (id == PSII_ROW_MUSIC_ON)
        cfg->music_on = cfg->music_on ? 0 : 1;
    else if (id == PSII_ROW_XLAT_ON)
        cfg->xlat_on = cfg->xlat_on ? 0 : 1;
    else if (id == PSII_ROW_MUSIC_PACK && f)
        cycle_pack(cfg->music_pack, sizeof cfg->music_pack, f->music_name, f->nmusic, dir);
    else if (id == PSII_ROW_XLAT_PACK && f)
        cycle_pack(cfg->xlat_patch, sizeof cfg->xlat_patch, f->xlat_name, f->nxlat, dir);
    else
        return 0;
    rebuild_at(m, cfg, f, id);
    return 1;
}

int psii_menu_adjust(PsiiMenu *m, PsiiLauncherCfg *cfg, const PsiiMenuFacts *f, int dir) {
    if (!m || !cfg || m->focus < 0) return PSII_ACT_NONE;
    if (!m->rows[m->focus].enabled) return PSII_ACT_NONE;
    if (!apply_cycle(m, cfg, f, dir)) return PSII_ACT_NONE;
    return PSII_ACT_APPLY;
}

int psii_menu_activate(PsiiMenu *m, PsiiLauncherCfg *cfg, const PsiiMenuFacts *f) {
    if (!m || m->focus < 0 || m->focus >= m->nrows) return PSII_ACT_NONE;
    PsiiMenuRow *r = &m->rows[m->focus];
    if (r->info || !r->enabled) return PSII_ACT_NONE;
    switch (r->id) {
    case PSII_ROW_START: return PSII_ACT_START;
    case PSII_ROW_QUIT: return PSII_ACT_QUIT;
    case PSII_ROW_SETTINGS:
        psii_menu_open(m, cfg, f, PSII_PAGE_SETTINGS, -1);
        return PSII_ACT_NONE;
    case PSII_ROW_MODS:
        psii_menu_open(m, cfg, f, PSII_PAGE_MODS, -1);
        return PSII_ACT_NONE;
    case PSII_ROW_SAVES:
        psii_menu_open(m, cfg, f, PSII_PAGE_SAVES, -1);
        return PSII_ACT_NONE;
    case PSII_ROW_MUSIC_ADD: return PSII_ACT_PICK_MUSIC;
    case PSII_ROW_XLAT_ADD: return PSII_ACT_PICK_XLAT;
    case PSII_ROW_TO_GAME:
        psii_menu_open(m, cfg, f, PSII_PAGE_GAME, -1);
        return PSII_ACT_NONE;
    case PSII_ROW_TO_DISPLAY:
        psii_menu_open(m, cfg, f, PSII_PAGE_DISPLAY, -1);
        return PSII_ACT_NONE;
    case PSII_ROW_TO_CHEATS:
        psii_menu_open(m, cfg, f, PSII_PAGE_CHEATS, -1);
        return PSII_ACT_NONE;
    case PSII_ROW_TO_ABOUT:
        psii_menu_open(m, cfg, f, PSII_PAGE_ABOUT, -1);
        return PSII_ACT_NONE;
    case PSII_ROW_ROM: return PSII_ACT_PICK_ROM;
    case PSII_ROW_SAVE: return PSII_ACT_PICK_DIR;
    case PSII_ROW_EXPORT: return PSII_ACT_EXPORT;
    case PSII_ROW_YES: return PSII_ACT_COPY_YES;
    case PSII_ROW_NO: return PSII_ACT_COPY_NO;
    case PSII_ROW_WIDE:
    case PSII_ROW_MODERN:
    case PSII_ROW_INTEGER:
    case PSII_ROW_FULL:
    case PSII_ROW_OPACITY:
    case PSII_ROW_EXP:
    case PSII_ROW_MST:
    case PSII_ROW_MUSIC_ON:
    case PSII_ROW_MUSIC_PACK:
    case PSII_ROW_XLAT_ON:
    case PSII_ROW_XLAT_PACK:
        if (!cfg) return PSII_ACT_NONE;
        apply_cycle(m, cfg, f, +1);
        return PSII_ACT_APPLY;
    default:
        return PSII_ACT_NONE;
    }
}

int psii_menu_back(PsiiMenu *m, const PsiiLauncherCfg *cfg, const PsiiMenuFacts *f) {
    if (!m) return PSII_ACT_NONE;
    int page = m->page;
    int parent = -1;
    int focus = -1;
    if (page == PSII_PAGE_SETTINGS) {
        parent = PSII_PAGE_MAIN;
        focus = PSII_ROW_SETTINGS;
    } else if (page == PSII_PAGE_MODS) {
        parent = PSII_PAGE_MAIN;
        focus = PSII_ROW_MODS;
    } else if (page == PSII_PAGE_SAVES) {
        parent = PSII_PAGE_MAIN;
        focus = PSII_ROW_SAVES;
    } else if (page == PSII_PAGE_GAME || page == PSII_PAGE_DISPLAY ||
               page == PSII_PAGE_CHEATS || page == PSII_PAGE_ABOUT) {
        parent = PSII_PAGE_SETTINGS;
        focus = page == PSII_PAGE_GAME ? PSII_ROW_TO_GAME :
                page == PSII_PAGE_DISPLAY ? PSII_ROW_TO_DISPLAY :
                page == PSII_PAGE_CHEATS ? PSII_ROW_TO_CHEATS : PSII_ROW_TO_ABOUT;
    } else if (page == PSII_PAGE_COPY) {
        parent = PSII_PAGE_GAME;
        focus = PSII_ROW_SAVE;
    }
    if (parent < 0) return PSII_ACT_BACK;
    psii_menu_open(m, cfg, f, parent, focus);
    return PSII_ACT_NONE;
}
