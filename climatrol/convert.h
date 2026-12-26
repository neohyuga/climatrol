#ifndef CLIM_CONVERT_H
#define CLIM_CONVERT_H

/* Add a music pack from a folder, an archive (zip, 7z or rar) or one WAV file. Desktop only.
 *
 * A folder or archive is converted: the 23 songs in WAV, MP3, FLAC or Ogg Vorbis. A file's song comes from
 * music.ini, else from a number in its name (track 1-23, or the song id 81-97) or its title. Loop points come
 * from music.ini, a .cue (REM LOOP) or the file's own loop, in that order.
 *
 * An archive holding only WAVs already named for their songs (by id, or by music.ini) is installed as it is,
 * and need not have all 23.
 *
 * Nothing is installed unless every file is good. */

enum {
    CLIM_CONVERT_OK = 0,
    CLIM_CONVERT_KEPT,       /* a pack of that name is installed and was not to be replaced */
    CLIM_CONVERT_FAILED
};

typedef struct {
    char pack[48];           /* the pack's name (the folder's or file's) */
    char msg[384];           /* KEPT, FAILED: what happened */
    int converted;           /* 0: installed as it was */
    int lowered;             /* songs saved at 32 kHz to fit the game's limit */
    int loops;               /* songs given loop points */
} ClimConvert;

typedef struct {
    /* Replace the installed pack of this name? NULL: no. */
    int (*replace)(void *ud, const char *pack);
    /* Before each file. total 0: unpacking; else converting, done counting from 0. May be NULL. */
    void (*progress)(void *ud, int done, int total, const char *file);
    void *ud;
} ClimConvertHost;

/* replace set: overwrite a pack of the same name without asking. */
int clim_add_music(const char *path, int replace, const ClimConvertHost *host, ClimConvert *out);

#endif
