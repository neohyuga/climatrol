#ifndef PSII_MODS_H
#define PSII_MODS_H
#include <stddef.h>

#define PSII_MOD_NAME 48

/* Names of installed packs, under the data directory's mods folder.
 * kind 0 is music (a directory), kind 1 is a translation (.ips or .bps). */
int psii_mods_list(int kind, char names[][PSII_MOD_NAME], int max);

/* Full path of an installed pack. 0 if it is not there. */
int psii_mods_music_path(const char *id, char *out, size_t n);
int psii_mods_xlat_path(const char *id, char *out, size_t n);

/* Copy a .zip of WAVs, or one .wav, into the music folder. id_out receives
 * the pack name. A bad archive is not kept. */
int psii_mods_install_music(const char *src, char *id_out, size_t id_n, char *err, size_t err_n);

/* Copy an .ips or .bps next to the other translations, after the patch has
 * been checked against the Rev A ROM. A patch that changes code is not kept. */
int psii_mods_install_xlat(const char *src, const char *rom_path, char *id_out, size_t id_n,
                           char *err, size_t err_n);

#endif
