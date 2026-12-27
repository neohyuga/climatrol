#ifndef CLIM_SETTINGS_H
#define CLIM_SETTINGS_H
#include "wide.h"
#include "wincfg.h"

/* Paths stored in config.ini. A longer value is ignored and the default is kept. */
#define CLIM_CFG_PATH 1024

/* Everything config.ini holds. The window fields are the stage 7 and 8 keys. */
typedef struct {
    ClimWindow win;
    int widescreen;                 /* CLIM_WIDE_OFF, CLIM_WIDE_16_9, or CLIM_WIDE_21_9 */
    int battle_detail;              /* 0 or 1: the party's battle sprites shaded (battler.h) */
    char rom_path[CLIM_CFG_PATH];   /* empty: the data directory's climatrol.bin */
    char save_dir[CLIM_CFG_PATH];   /* empty: the XDG data directory, or the app files directory */
    int music_on;                   /* 0 or 1. Off applies no pack, even if one is chosen. */
    char music_pack[CLIM_CFG_PATH]; /* installed pack id, not a full path */
} ClimLauncherCfg;

void clim_launcher_cfg_default(ClimLauncherCfg *c);

/* A missing file, a bad line, an unknown key, or a value this port does not accept leaves
 * that field at its default. Nothing is printed. */
void clim_launcher_cfg_load(ClimLauncherCfg *c);

/* Write every key. 1 on success. */
int clim_launcher_cfg_save(const ClimLauncherCfg *c);

/* The config spelling of a widescreen mode, or NULL. */
const char *clim_wide_name(int mode);

/* CLIM_WIDE_* or -1 when s is not off, 16:9, or 21:9. */
int clim_wide_from_name(const char *s);

#endif
