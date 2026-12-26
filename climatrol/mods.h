#ifndef CLIM_MODS_H
#define CLIM_MODS_H
#include <stddef.h>

#define CLIM_MOD_NAME 48

/* Names of installed music packs: the directories under the data directory's mods/music. */
int clim_mods_list(char names[][CLIM_MOD_NAME], int max);

/* Full path of an installed pack. 0 if it is not there. */
int clim_mods_music_path(const char *id, char *out, size_t n);

/* Copy a .zip of WAVs, or one .wav, into the music folder. id_out receives
 * the pack name. A bad archive is not kept. */
int clim_mods_install_music(const char *src, char *id_out, size_t id_n, char *err, size_t err_n);

/* The folder the packs are in. */
int clim_mods_music_root(char *out, size_t n);

/* Delete a file or folder and what is in it, without following links. 0 when done or not there. */
int clim_mods_remove_tree(const char *path);

#endif
