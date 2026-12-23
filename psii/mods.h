#ifndef PSII_MODS_H
#define PSII_MODS_H
#include <stddef.h>

#define PSII_MOD_NAME 48

/* Names of installed music packs: the directories under the data directory's mods/music. */
int psii_mods_list(char names[][PSII_MOD_NAME], int max);

/* Full path of an installed pack. 0 if it is not there. */
int psii_mods_music_path(const char *id, char *out, size_t n);

/* Copy a .zip of WAVs, or one .wav, into the music folder. id_out receives
 * the pack name. A bad archive is not kept. */
int psii_mods_install_music(const char *src, char *id_out, size_t id_n, char *err, size_t err_n);

#endif
