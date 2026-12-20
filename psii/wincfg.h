#ifndef PSII_WINCFG_H
#define PSII_WINCFG_H

typedef struct {
    int width, height;
    int fullscreen;
    int integer_scale;
    int touch_opacity; /* 0 to 100. The on-screen pad is drawn at this opacity. */
} PsiiWindow;

void psii_window_default(PsiiWindow *w);

/* Read the window keys from config.ini. A missing file, a bad line, or a
 * value outside the accepted range leaves that field at its default.
 * Nothing is printed. Other keys in the file are ignored here. */
void psii_window_load(PsiiWindow *w);

/* Write the window keys. Other keys already in the file are kept. 1 on success. */
int psii_window_save(const PsiiWindow *w);

/* fullscreen_flag is -1 to keep the loaded value, 0 or 1 to override it.
 * scale is 0 to keep the size, or 1..8 to set 320*scale by 224*scale. */
void psii_window_apply(PsiiWindow *w, int fullscreen_flag, int scale);

#endif
