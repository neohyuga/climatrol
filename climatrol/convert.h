#ifndef CLIM_CONVERT_H
#define CLIM_CONVERT_H

/* Turn a folder holding the 23 songs (WAV, MP3, FLAC or Ogg Vorbis) into an installed music pack. Desktop only.
 *
 * A file's song comes from the folder's music.ini, else from a number in its name (track 1-23, or the song id
 * 81-97) or its title. Loop points come from music.ini, a .cue (REM LOOP) or the file's own loop, in that order.
 * Nothing is installed unless every file converts. */

enum {
    CLIM_CONVERT_OK = 0,
    CLIM_CONVERT_EXISTS,     /* a pack of that name is installed: call again with replace set */
    CLIM_CONVERT_FAILED
};

typedef struct {
    char pack[48];           /* the pack's name (the folder's) */
    char msg[384];           /* FAILED: what was wrong */
    int lowered;             /* songs saved at 32 kHz to fit the game's limit */
    int loops;               /* songs given loop points */
} ClimConvert;

/* progress (may be NULL) is called before each song, done counting from 0. */
int clim_convert_music(const char *dir, int replace,
                       void (*progress)(void *ud, int done, int total, const char *file), void *ud,
                       ClimConvert *out);

#endif
