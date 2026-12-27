#ifndef CLIM_MENU_H
#define CLIM_MENU_H

#include "mods.h"
#include "settings.h"

/* Launcher pages and rows. No SDL: the window code draws whatever this builds. */

enum {
    CLIM_PAGE_MAIN = 0,
    CLIM_PAGE_SETTINGS,
    CLIM_PAGE_COPY
};

enum {
    CLIM_ROW_START = 1,
    CLIM_ROW_WIDE,
    CLIM_ROW_SETTINGS,
    CLIM_ROW_QUIT,
    CLIM_ROW_ROM,
    CLIM_ROW_SAVE,
    CLIM_ROW_EXPORT,
    CLIM_ROW_MUSIC,
    CLIM_ROW_MUSIC_ADD,
    CLIM_ROW_INTEGER,
    CLIM_ROW_FULL,
    CLIM_ROW_OPACITY,
    CLIM_ROW_BUTTONS,
    CLIM_ROW_YES,
    CLIM_ROW_NO,
    CLIM_ROW_MUSIC_CONVERT,
    CLIM_ROW_BATTLE_DETAIL
};

enum {
    CLIM_ACT_NONE = 0,
    CLIM_ACT_APPLY,       /* a setting changed; stay on this page */
    CLIM_ACT_START,
    CLIM_ACT_QUIT,
    CLIM_ACT_BACK,        /* back from the main page: quit, or background on Android */
    CLIM_ACT_PICK_ROM,
    CLIM_ACT_PICK_DIR,
    CLIM_ACT_EXPORT,
    CLIM_ACT_COPY_YES,
    CLIM_ACT_COPY_NO,
    CLIM_ACT_PICK_MUSIC,
    CLIM_ACT_CONVERT_MUSIC
};

#define CLIM_MENU_PACKS 8

#define CLIM_MENU_ROWS 16

typedef struct {
    int id;
    char label[48];
    char value[160];
    int enabled;          /* 0: confirm does nothing, but the row can stay focused */
    int info;             /* 1: not focusable, confirm does nothing */
} ClimMenuRow;

typedef struct {
    int page;
    int focus;            /* -1 when every row is info */
    ClimMenuRow rows[CLIM_MENU_ROWS];
    int nrows;
    char title[48];
    char note[384];
} ClimMenu;

/* What the window knows and the menu does not look up itself. */
typedef struct {
    int android;
    int show_opacity;     /* touch opacity row */
    int show_fullscreen;
    int no_dialogs;       /* a console: no file or folder dialogs, so no Add rows and no save folder pick */
    int save_locked;      /* a command-line save path wins for this run */
    int save_exists;      /* the file the game would use is already there */
    int start_ok;
    char start_why[192];
    char rom_shown[160];
    char save_shown[160];
    char version[32];
    char copy_note[384];
    char status[384];
    char music_name[CLIM_MENU_PACKS][CLIM_MOD_NAME];
    int nmusic;
} ClimMenuFacts;

/* focus_id is a CLIM_ROW_* to land on, or -1 for the first selectable row. */
void clim_menu_open(ClimMenu *m, const ClimLauncherCfg *cfg, const ClimMenuFacts *f,
                    int page, int focus_id);

void clim_menu_move(ClimMenu *m, int dir);
int  clim_menu_activate(ClimMenu *m, ClimLauncherCfg *cfg, const ClimMenuFacts *f);
int  clim_menu_adjust(ClimMenu *m, ClimLauncherCfg *cfg, const ClimMenuFacts *f, int dir);
int  clim_menu_back(ClimMenu *m, const ClimLauncherCfg *cfg, const ClimMenuFacts *f);

#endif
