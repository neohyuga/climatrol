#ifndef PSII_USERDIR_H
#define PSII_USERDIR_H
#include <stddef.h>

/* $XDG_DATA_HOME/psii-recomp, or ~/.local/share/psii-recomp. 0 if neither
 * XDG_DATA_HOME nor HOME is set, or the path does not fit in out. */
int psii_data_dir(char *out, size_t n);

/* $XDG_CONFIG_HOME/psii-recomp, or ~/.config/psii-recomp. 0 if neither is set. */
int psii_config_dir(char *out, size_t n);

#ifdef __ANDROID__
/* The activity's files directory. Data and config both use it.
 * Call this before psii_data_dir. A null or empty path clears it. */
void psii_set_storage_root(const char *path);
#endif

/* mkdir -p. 0 on success, including when the directory already exists. */
int psii_mkdir_p(const char *path);

/* Write n bytes to path. The bytes go to a temporary file in the same
 * directory, which is fsynced and then renamed over path, so a crash cannot
 * leave a half-written file in its place. 1 on success. */
int psii_write_atomic(const char *path, const void *data, size_t n);

/* Choose the battery-save path. An explicit path is used as given. Otherwise
 * the file is <data dir>/psii.sram, and the directory is created. If that
 * file does not exist yet and rom_path.sram does (8 KB or 16 KB), it is
 * copied once; the original is never deleted. 0 only when out is too small. */
int psii_resolve_save_path(const char *explicit_path, const char *rom_path, char *out, size_t n);

#endif
