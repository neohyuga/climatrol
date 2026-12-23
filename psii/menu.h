#ifndef PSII_MENU_H
#define PSII_MENU_H

#include "mods.h"
#include "settings.h"

/* Launcher pages and rows. No SDL: the window code draws whatever this builds. */

enum {
    PSII_PAGE_MAIN = 0,
    PSII_PAGE_SETTINGS,
    PSII_PAGE_COPY
};

enum {
    PSII_ROW_START = 1,
    PSII_ROW_WIDE,
    PSII_ROW_SETTINGS,
    PSII_ROW_QUIT,
    PSII_ROW_ROM,
    PSII_ROW_SAVE,
    PSII_ROW_EXPORT,
    PSII_ROW_MUSIC,
    PSII_ROW_MUSIC_ADD,
    PSII_ROW_INTEGER,
    PSII_ROW_FULL,
    PSII_ROW_OPACITY,
    PSII_ROW_YES,
    PSII_ROW_NO
};

enum {
    PSII_ACT_NONE = 0,
    PSII_ACT_APPLY,       /* a setting changed; stay on this page */
    PSII_ACT_START,
    PSII_ACT_QUIT,
    PSII_ACT_BACK,        /* back from the main page: quit, or background on Android */
    PSII_ACT_PICK_ROM,
    PSII_ACT_PICK_DIR,
    PSII_ACT_EXPORT,
    PSII_ACT_COPY_YES,
    PSII_ACT_COPY_NO,
    PSII_ACT_PICK_MUSIC
};

#define PSII_MENU_PACKS 8

#define PSII_MENU_ROWS 12

typedef struct {
    int id;
    char label[48];
    char value[160];
    int enabled;          /* 0: confirm does nothing, but the row can stay focused */
    int info;             /* 1: not focusable, confirm does nothing */
} PsiiMenuRow;

typedef struct {
    int page;
    int focus;            /* -1 when every row is info */
    PsiiMenuRow rows[PSII_MENU_ROWS];
    int nrows;
    char title[48];
    char note[384];
} PsiiMenu;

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
    char status[192];
    char music_name[PSII_MENU_PACKS][PSII_MOD_NAME];
    int nmusic;
} PsiiMenuFacts;

/* focus_id is a PSII_ROW_* to land on, or -1 for the first selectable row. */
void psii_menu_open(PsiiMenu *m, const PsiiLauncherCfg *cfg, const PsiiMenuFacts *f,
                    int page, int focus_id);

void psii_menu_move(PsiiMenu *m, int dir);
int  psii_menu_activate(PsiiMenu *m, PsiiLauncherCfg *cfg, const PsiiMenuFacts *f);
int  psii_menu_adjust(PsiiMenu *m, PsiiLauncherCfg *cfg, const PsiiMenuFacts *f, int dir);
int  psii_menu_back(PsiiMenu *m, const PsiiLauncherCfg *cfg, const PsiiMenuFacts *f);

#endif
