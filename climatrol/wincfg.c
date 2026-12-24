#include "wincfg.h"
#include "settings.h"

void clim_window_default(ClimWindow *w) {
    w->width = 960;
    w->height = 672;
    w->fullscreen = 0;
    w->integer_scale = 0;
    w->touch_opacity = 65;
    w->swap_buttons = 0;
}

void clim_window_load(ClimWindow *w) {
    ClimLauncherCfg c;
    clim_launcher_cfg_load(&c);
    *w = c.win;
}

int clim_window_save(const ClimWindow *w) {
    ClimLauncherCfg c;
    clim_launcher_cfg_load(&c);
    c.win = *w;
    return clim_launcher_cfg_save(&c);
}

void clim_window_apply(ClimWindow *w, int fullscreen_flag, int scale) {
    if (fullscreen_flag == 0 || fullscreen_flag == 1) w->fullscreen = fullscreen_flag;
    if (scale >= 1 && scale <= 8) {
        w->width = 320 * scale;
        w->height = 224 * scale;
    }
}
