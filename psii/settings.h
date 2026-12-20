#ifndef PSII_SETTINGS_H
#define PSII_SETTINGS_H
#include "wide.h"
#include "wincfg.h"

/* Paths stored in config.ini. A longer value is ignored and the default is kept. */
#define PSII_CFG_PATH 1024

/* Everything config.ini holds. The window fields are the stage 7 and 8 keys. */
typedef struct {
    PsiiWindow win;
    int widescreen;                 /* PSII_WIDE_OFF, PSII_WIDE_16_9, or PSII_WIDE_21_9 */
    int modern_menus;               /* 0: the game's own windows. 1: the port draws its Modern menus (psii/modern.h). */
    char rom_path[PSII_CFG_PATH];   /* empty: the data directory's psii.bin */
    char save_dir[PSII_CFG_PATH];   /* empty: the XDG data directory, or the app files directory */
    int exp_mult;                   /* 1, 2, 3, 4, or 8 */
    int mst_mult;
    int music_on;                   /* 0 or 1. Off applies no pack, even if one is chosen. */
    char music_pack[PSII_CFG_PATH]; /* installed pack id, not a full path */
    int xlat_on;
    char xlat_patch[PSII_CFG_PATH]; /* installed patch file name */
} PsiiLauncherCfg;

void psii_launcher_cfg_default(PsiiLauncherCfg *c);

/* A missing file, a bad line, or a value this port does not accept leaves
 * that field at its default. Nothing is printed. */
void psii_launcher_cfg_load(PsiiLauncherCfg *c);

/* Write every key. 1 on success. */
int psii_launcher_cfg_save(const PsiiLauncherCfg *c);

/* 1 when n is 1, 2, 3, 4, or 8. */
int psii_mult_ok(int n);

/* The config spelling of a widescreen mode, or NULL. */
const char *psii_wide_name(int mode);

/* PSII_WIDE_* or -1 when s is not off, 16:9, or 21:9. */
int psii_wide_from_name(const char *s);

#endif
