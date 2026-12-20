#ifndef PSII_LAUNCHER_H
#define PSII_LAUNCHER_H

#include "menu.h"

#include <SDL3/SDL.h>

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
    int open_page;            /* PSII_PAGE_*; the first page, then Main after a game */
    int auto_start;           /* PSII_CYCLE: leave at once when Start is ready */
    SDL_Gamepad **pad;        /* shared with the game; may be null */
    char status[192];
} PsiiLauncherHost;

int psii_launcher_run(PsiiLauncherCfg *cfg, PsiiLauncherHost *host,
                      char *save_out, size_t save_n);

#endif
