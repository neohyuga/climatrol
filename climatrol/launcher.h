#ifndef CLIM_LAUNCHER_H
#define CLIM_LAUNCHER_H

#include "menu.h"

#include "sdl_compat.h"

/* The menu loop. 1 = start the game, 0 = quit.
 * On start, session_rom is the cartridge and save_out is the save file. */
typedef struct {
    SDL_Window *win;
    SDL_Renderer *ren;
    int android;
    int show_opacity;
    int show_fullscreen;
    int save_locked;
    char *session_rom;
    size_t session_rom_n;
    int open_page;            /* CLIM_PAGE_*; the first page, then Main after a game */
    int auto_start;           /* CLIM_CYCLE: leave at once when Start is ready */
    SDL_Gamepad **pad;        /* shared with the game; may be null */
    char status[192];
} ClimLauncherHost;

#ifdef CLIM_SWITCH
#include "padmap.h"
/* The Switch front end reads the pad with libnx (Nintendo's A confirms, B goes back). 1 when a pad was read. */
int clim_switch_pad(ClimPad *out);
#endif

/* "Are you sure?" in the launcher's style, over whatever `back` draws (it must not present). 1: go ahead. The safe
 * choice is selected at first. Returns once the buttons that answered have been let go. `pad` may be null;
 * `line2` may be null. */
int clim_confirm(SDL_Renderer *ren, SDL_Gamepad **pad, int swap_buttons, void (*back)(void *), void *back_ud,
                 const char *question, const char *line1, const char *line2, const char *stay, const char *go);

int clim_launcher_run(ClimLauncherCfg *cfg, ClimLauncherHost *host,
                      char *save_out, size_t save_n);

#endif
