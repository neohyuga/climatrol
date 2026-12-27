#include "menu.h"

#include <stdio.h>
#include <string.h>

static void text(char *dst, size_t n, const char *s) {
    if (!s) s = "";
    snprintf(dst, n, "%s", s);
}

static void add_row(ClimMenu *m, int id, const char *label, const char *value, int enabled, int info) {
    if (m->nrows >= CLIM_MENU_ROWS) return;
    ClimMenuRow *r = &m->rows[m->nrows++];
    memset(r, 0, sizeof *r);
    r->id = id;
    text(r->label, sizeof r->label, label);
    text(r->value, sizeof r->value, value);
    r->enabled = enabled;
    r->info = info;
}

static int find_id(const ClimMenu *m, int id) {
    for (int i = 0; i < m->nrows; i++)
        if (m->rows[i].id == id && !m->rows[i].info) return i;
    return -1;
}

static int first_selectable(const ClimMenu *m) {
    for (int i = 0; i < m->nrows; i++)
        if (!m->rows[i].info) return i;
    return -1;
}

static const int k_opacity[] = {0, 25, 50, 65, 80, 100};
static const int k_wide[] = {CLIM_WIDE_OFF, CLIM_WIDE_16_9, CLIM_WIDE_21_9};

/* Music is one row: Off, then each installed pack. dir steps through that list and wraps. */
static void cycle_music(ClimLauncherCfg *cfg, const ClimMenuFacts *f, int dir) {
    if (f->nmusic <= 0) return;
    int at = 0;                      /* 0: Off. i + 1: pack i */
    for (int i = 0; cfg->music_on && i < f->nmusic; i++)
        if (!strcmp(f->music_name[i], cfg->music_pack)) at = i + 1;
    int n = f->nmusic + 1;
    at = dir < 0 ? (at + n - 1) % n : (at + 1) % n;
    cfg->music_on = at > 0;
    if (at > 0) snprintf(cfg->music_pack, sizeof cfg->music_pack, "%s", f->music_name[at - 1]);
}

static int cycle_list(const int *v, int n, int cur, int dir) {
    int i;
    for (i = 0; i < n; i++)
        if (v[i] == cur) break;
    if (i == n) return dir < 0 ? v[n - 1] : v[0];
    if (dir < 0) return v[(i + n - 1) % n];
    return v[(i + 1) % n];
}

static void rebuild_at(ClimMenu *m, const ClimLauncherCfg *cfg, const ClimMenuFacts *f, int focus_id) {
    int page = m->page;
    clim_menu_open(m, cfg, f, page, focus_id);
}

void clim_menu_open(ClimMenu *m, const ClimLauncherCfg *cfg, const ClimMenuFacts *f,
                    int page, int focus_id) {
    memset(m, 0, sizeof *m);
    m->page = page;
    m->focus = -1;
    if (!cfg || !f) return;
    if (page == CLIM_PAGE_MAIN) {
        const char *wide = cfg->widescreen == CLIM_WIDE_OFF ? "Off" : clim_wide_name(cfg->widescreen);
        text(m->title, sizeof m->title, "Climatrol");
        add_row(m, CLIM_ROW_START, "Start game", f->start_ok ? "Ready" : "Not ready", f->start_ok, 0);
        add_row(m, CLIM_ROW_WIDE, "Widescreen", wide ? wide : "Off", 1, 0);
        add_row(m, CLIM_ROW_SETTINGS, "Settings", "", 1, 0);
        add_row(m, CLIM_ROW_QUIT, "Quit", "", 1, 0);
        if (!f->start_ok) text(m->note, sizeof m->note, f->start_why);
    } else if (page == CLIM_PAGE_SETTINGS) {
        text(m->title, sizeof m->title, "Settings");
        add_row(m, CLIM_ROW_ROM, "ROM", f->rom_shown, 1, 0);
        {
            int can_pick = !f->save_locked && !f->android && !f->no_dialogs;
            add_row(m, CLIM_ROW_SAVE, can_pick ? "Save folder" : "Save file",
                    f->save_shown, can_pick, 0);
        }
        if (f->android)
            add_row(m, CLIM_ROW_EXPORT, "Copy save", f->save_exists ? "" : "No save yet",
                    f->save_exists, 0);
        add_row(m, CLIM_ROW_MUSIC, "Music", cfg->music_on && cfg->music_pack[0] ? cfg->music_pack : "Off",
                f->nmusic > 0, 0);
        if (!f->no_dialogs) add_row(m, CLIM_ROW_MUSIC_ADD, "Add music from a file...", "", 1, 0);
        /* needs a folder dialog, which Android and the Switch lack */
        if (!f->no_dialogs && !f->android)
            add_row(m, CLIM_ROW_MUSIC_CONVERT, "Add music from a folder...", "", 1, 0);
        add_row(m, CLIM_ROW_BATTLE_DETAIL, "Battle sprite detail", cfg->battle_detail ? "On" : "Off", 1, 0);
        add_row(m, CLIM_ROW_INTEGER, "Integer scale", cfg->win.integer_scale ? "On" : "Off", 1, 0);
        if (f->show_fullscreen)
            add_row(m, CLIM_ROW_FULL, "Fullscreen", cfg->win.fullscreen ? "On" : "Off", 1, 0);
        if (f->android)
            add_row(m, CLIM_ROW_BUTTONS, "Button layout", cfg->win.swap_buttons ? "Nintendo" : "Standard", 1, 0);
        if (f->show_opacity) {
            char opacity[16];
            int o = cfg->win.touch_opacity;
            if (o < 0) o = 0;
            if (o > 100) o = 100;
            snprintf(opacity, sizeof opacity, "%d%%", o);
            add_row(m, CLIM_ROW_OPACITY, "Touch opacity", opacity, 1, 0);
        }
        add_row(m, 0, "Version", f->version, 1, 1);
        add_row(m, 0, "Translation", "ExcalZ", 1, 1);
        add_row(m, 0, "Improvements", "FlamePurge", 1, 1);
        if (f->status[0]) text(m->note, sizeof m->note, f->status);
        else if (!f->start_ok) text(m->note, sizeof m->note, f->start_why);
        else if (f->save_locked)
            text(m->note, sizeof m->note, "This run uses the save path from the command line.");
        else if (f->android)
            text(m->note, sizeof m->note, "The save stays in this app's files folder.");
        else if (f->no_dialogs)
            text(m->note, sizeof m->note, "Copy music packs to switch/climatrol/mods/music/<name>/ on the SD card.");
    } else if (page == CLIM_PAGE_COPY) {
        text(m->title, sizeof m->title, "Copy save?");
        add_row(m, CLIM_ROW_YES, "Yes, copy it", "", 1, 0);
        add_row(m, CLIM_ROW_NO, "No, start without it", "", 1, 0);
        text(m->note, sizeof m->note, f->copy_note);
    }
    if (focus_id > 0) m->focus = find_id(m, focus_id);
    if (m->focus < 0) m->focus = first_selectable(m);
}

void clim_menu_move(ClimMenu *m, int dir) {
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

static int focused(const ClimMenu *m) {
    if (!m || m->focus < 0 || m->focus >= m->nrows) return 0;
    return m->rows[m->focus].id;
}

static int apply_cycle(ClimMenu *m, ClimLauncherCfg *cfg, const ClimMenuFacts *f, int dir) {
    int id = focused(m);
    if (id == CLIM_ROW_WIDE)
        cfg->widescreen = cycle_list(k_wide, 3, cfg->widescreen, dir);
    else if (id == CLIM_ROW_BATTLE_DETAIL)
        cfg->battle_detail = cfg->battle_detail ? 0 : 1;
    else if (id == CLIM_ROW_INTEGER)
        cfg->win.integer_scale = cfg->win.integer_scale ? 0 : 1;
    else if (id == CLIM_ROW_FULL)
        cfg->win.fullscreen = cfg->win.fullscreen ? 0 : 1;
    else if (id == CLIM_ROW_OPACITY)
        cfg->win.touch_opacity = cycle_list(k_opacity, 6, cfg->win.touch_opacity, dir);
    else if (id == CLIM_ROW_BUTTONS)
        cfg->win.swap_buttons = cfg->win.swap_buttons ? 0 : 1;
    else if (id == CLIM_ROW_MUSIC && f)
        cycle_music(cfg, f, dir);
    else
        return 0;
    rebuild_at(m, cfg, f, id);
    return 1;
}

int clim_menu_adjust(ClimMenu *m, ClimLauncherCfg *cfg, const ClimMenuFacts *f, int dir) {
    if (!m || !cfg || m->focus < 0) return CLIM_ACT_NONE;
    if (!m->rows[m->focus].enabled) return CLIM_ACT_NONE;
    if (!apply_cycle(m, cfg, f, dir)) return CLIM_ACT_NONE;
    return CLIM_ACT_APPLY;
}

int clim_menu_activate(ClimMenu *m, ClimLauncherCfg *cfg, const ClimMenuFacts *f) {
    if (!m || m->focus < 0 || m->focus >= m->nrows) return CLIM_ACT_NONE;
    ClimMenuRow *r = &m->rows[m->focus];
    if (r->info || !r->enabled) return CLIM_ACT_NONE;
    switch (r->id) {
    case CLIM_ROW_START: return CLIM_ACT_START;
    case CLIM_ROW_QUIT: return CLIM_ACT_QUIT;
    case CLIM_ROW_SETTINGS:
        clim_menu_open(m, cfg, f, CLIM_PAGE_SETTINGS, -1);
        return CLIM_ACT_NONE;
    case CLIM_ROW_MUSIC_ADD: return CLIM_ACT_PICK_MUSIC;
    case CLIM_ROW_MUSIC_CONVERT: return CLIM_ACT_CONVERT_MUSIC;
    case CLIM_ROW_ROM: return CLIM_ACT_PICK_ROM;
    case CLIM_ROW_SAVE: return CLIM_ACT_PICK_DIR;
    case CLIM_ROW_EXPORT: return CLIM_ACT_EXPORT;
    case CLIM_ROW_YES: return CLIM_ACT_COPY_YES;
    case CLIM_ROW_NO: return CLIM_ACT_COPY_NO;
    case CLIM_ROW_WIDE:
    case CLIM_ROW_MUSIC:
    case CLIM_ROW_BATTLE_DETAIL:
    case CLIM_ROW_INTEGER:
    case CLIM_ROW_FULL:
    case CLIM_ROW_OPACITY:
    case CLIM_ROW_BUTTONS:
        if (!cfg) return CLIM_ACT_NONE;
        apply_cycle(m, cfg, f, +1);
        return CLIM_ACT_APPLY;
    default:
        return CLIM_ACT_NONE;
    }
}

int clim_menu_back(ClimMenu *m, const ClimLauncherCfg *cfg, const ClimMenuFacts *f) {
    if (!m) return CLIM_ACT_NONE;
    int page = m->page;
    int parent = -1;
    int focus = -1;
    if (page == CLIM_PAGE_SETTINGS) {
        parent = CLIM_PAGE_MAIN;
        focus = CLIM_ROW_SETTINGS;
    } else if (page == CLIM_PAGE_COPY) {
        parent = CLIM_PAGE_SETTINGS;
        focus = CLIM_ROW_SAVE;
    }
    if (parent < 0) return CLIM_ACT_BACK;
    clim_menu_open(m, cfg, f, parent, focus);
    return CLIM_ACT_NONE;
}
