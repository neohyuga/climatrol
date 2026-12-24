#ifndef CLIM_WINCFG_H
#define CLIM_WINCFG_H

typedef struct {
    int width, height;
    int fullscreen;
    int integer_scale;
    int touch_opacity; /* 0 to 100. The on-screen pad is drawn at this opacity. */
    int swap_buttons;  /* 1: a Nintendo-layout pad that reports its printed letters (Android) */
} ClimWindow;

void clim_window_default(ClimWindow *w);

/* Read the window keys from config.ini. A missing file, a bad line, or a
 * value outside the accepted range leaves that field at its default.
 * Nothing is printed. Other keys in the file are ignored here. */
void clim_window_load(ClimWindow *w);

/* Write the window keys. Other keys already in the file are kept. 1 on success. */
int clim_window_save(const ClimWindow *w);

/* fullscreen_flag is -1 to keep the loaded value, 0 or 1 to override it.
 * scale is 0 to keep the size, or 1..8 to set 320*scale by 224*scale. */
void clim_window_apply(ClimWindow *w, int fullscreen_flag, int scale);

#endif
