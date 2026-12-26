#ifndef CLIM_LAUNCHER_ART_H
#define CLIM_LAUNCHER_ART_H

/* The launcher's pixel art, computed rather than shipped: this port's own work, nothing taken from the game.
 * No SDL. Pixels are bytes R, G, B, A, row after row, w * h * 4 in all. */

/* Evening on Motavia in full colour: two worlds in the sky, the Climatrol tower and its weather rings, and a
 * grid floor. Meant to be shown with each pixel enlarged. */
void clim_art_background(unsigned char *px, int w, int h);

/* The pixel font, ASCII 32 to 126, as white letters on clear: 16 cells a row, 6 rows.
 * A capital is 7 pixels high; the two rows under it are for descenders. */
#define CLIM_FONT_CELL_W 8
#define CLIM_FONT_CELL_H 10
#define CLIM_FONT_W (16 * CLIM_FONT_CELL_W)
#define CLIM_FONT_H (6 * CLIM_FONT_CELL_H)

/* advance[c - 32] is how far the pen moves after c, the gap between letters included. */
void clim_art_font(unsigned char px[CLIM_FONT_W * CLIM_FONT_H * 4], unsigned char advance[95]);

/* The app's icon, size * size: the tower and its rings. packaging/climatrol.png and .jpg are this at 128,
 * each pixel doubled. */
void clim_art_icon(unsigned char *px, int size);

/* A heading in the pixel font at three times its size, coloured, outlined and shadowed, clear elsewhere.
 * The first letter's top left is at (CLIM_TITLE_PAD, CLIM_TITLE_PAD). px holds the w * h of the size call. */
#define CLIM_TITLE_PAD 2
void clim_art_title_size(const char *s, int *w, int *h);
void clim_art_title(const char *s, unsigned char *px);

#endif
