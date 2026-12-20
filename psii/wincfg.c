#include "wincfg.h"
#include "settings.h"

void psii_window_default(PsiiWindow *w) {
    w->width = 960;
    w->height = 672;
    w->fullscreen = 0;
    w->integer_scale = 0;
    w->touch_opacity = 65;
}

void psii_window_load(PsiiWindow *w) {
    PsiiLauncherCfg c;
    psii_launcher_cfg_load(&c);
    *w = c.win;
}

int psii_window_save(const PsiiWindow *w) {
    PsiiLauncherCfg c;
    psii_launcher_cfg_load(&c);
    c.win = *w;
    return psii_launcher_cfg_save(&c);
}

void psii_window_apply(PsiiWindow *w, int fullscreen_flag, int scale) {
    if (fullscreen_flag == 0 || fullscreen_flag == 1) w->fullscreen = fullscreen_flag;
    if (scale >= 1 && scale <= 8) {
        w->width = 320 * scale;
        w->height = 224 * scale;
    }
}
