#ifndef PSII_MENU_H
#define PSII_MENU_H

#include "mods.h"
#include "settings.h"
#include "slots.h"

/* Launcher pages and rows. No SDL: the window code draws whatever this builds. */

enum {
    PSII_PAGE_MAIN = 0,
    PSII_PAGE_SETTINGS,
    PSII_PAGE_GAME,
    PSII_PAGE_DISPLAY,
    PSII_PAGE_CHEATS,
    PSII_PAGE_ABOUT,
    PSII_PAGE_COPY,
    PSII_PAGE_MODS,
    PSII_PAGE_SAVES
};

enum {
    PSII_ROW_START = 1,
    PSII_ROW_SETTINGS,
    PSII_ROW_QUIT,
    PSII_ROW_TO_GAME,
    PSII_ROW_TO_DISPLAY,
    PSII_ROW_TO_CHEATS,
    PSII_ROW_TO_ABOUT,
    PSII_ROW_ROM,
    PSII_ROW_SAVE,
    PSII_ROW_EXPORT,
    PSII_ROW_WIDE,
    PSII_ROW_MODERN,
    PSII_ROW_INTEGER,
    PSII_ROW_FULL,
    PSII_ROW_OPACITY,
    PSII_ROW_EXP,
    PSII_ROW_MST,
    PSII_ROW_YES,
    PSII_ROW_NO,
    PSII_ROW_MODS,
    PSII_ROW_SAVES,
    PSII_ROW_MUSIC_ON,
    PSII_ROW_MUSIC_PACK,
    PSII_ROW_MUSIC_ADD,
    PSII_ROW_XLAT_ON,
    PSII_ROW_XLAT_PACK,
    PSII_ROW_XLAT_ADD,
    PSII_ROW_SLOT1,
    PSII_ROW_SLOT2,
    PSII_ROW_SLOT3,
    PSII_ROW_SLOT4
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
    PSII_ACT_PICK_MUSIC,
    PSII_ACT_PICK_XLAT
};

#define PSII_MENU_PACKS 8

#define PSII_MENU_ROWS 12

typedef struct {
    int id;
    char label[48];
    char value[160];
    int enabled;          /* 0: confirm does nothing, but the row can stay focused */
    int info;             /* 1: not focusable, confirm does nothing */
    int green;            /* 1: draw the row in green (the newest dated save) */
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
    char config_path[160];
    char copy_note[384];
    char status[192];
    char music_name[PSII_MENU_PACKS][PSII_MOD_NAME];
    int nmusic;
    char xlat_name[PSII_MENU_PACKS][PSII_MOD_NAME];
    int nxlat;
    PsiiSlotView slot[4];
} PsiiMenuFacts;

/* focus_id is a PSII_ROW_* to land on, or -1 for the first selectable row. */
void psii_menu_open(PsiiMenu *m, const PsiiLauncherCfg *cfg, const PsiiMenuFacts *f,
                    int page, int focus_id);

void psii_menu_move(PsiiMenu *m, int dir);
int  psii_menu_activate(PsiiMenu *m, PsiiLauncherCfg *cfg, const PsiiMenuFacts *f);
int  psii_menu_adjust(PsiiMenu *m, PsiiLauncherCfg *cfg, const PsiiMenuFacts *f, int dir);
int  psii_menu_back(PsiiMenu *m, const PsiiLauncherCfg *cfg, const PsiiMenuFacts *f);

#endif
