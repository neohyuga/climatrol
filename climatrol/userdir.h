#ifndef CLIM_USERDIR_H
#define CLIM_USERDIR_H
#include <stddef.h>

/* $XDG_DATA_HOME/climatrol, or ~/.local/share/climatrol. 0 if neither
 * XDG_DATA_HOME nor HOME is set, or the path does not fit in out. */
int clim_data_dir(char *out, size_t n);

/* $XDG_CONFIG_HOME/climatrol, or ~/.config/climatrol. 0 if neither is set. */
int clim_config_dir(char *out, size_t n);

#ifdef __ANDROID__
/* The activity's files directory. Data and config both use it.
 * Call this before clim_data_dir. A null or empty path clears it. */
void clim_set_storage_root(const char *path);
#endif

/* mkdir -p. 0 on success, including when the directory already exists. */
int clim_mkdir_p(const char *path);

/* Write n bytes to path. The bytes go to a temporary file in the same
 * directory, which is fsynced and then renamed over path, so a crash cannot
 * leave a half-written file in its place. 1 on success. */
int clim_write_atomic(const char *path, const void *data, size_t n);

/* The save's file name. */
#define CLIM_SAVE_NAME "climatrol.sram"

/* Choose the battery-save path. An explicit path is used as given. Otherwise
 * the file is <data dir>/CLIM_SAVE_NAME, and the directory is created. With no data directory it is
 * rom_path.sram. 0 only when out is too small. */
int clim_resolve_save_path(const char *explicit_path, const char *rom_path, char *out, size_t n);

/* Same as clim_resolve_save_path, but a non-empty save_dir is used instead of
 * the data directory. The directory is created. On Android save_dir is ignored, because
 * the save stays in the app's files directory. An explicit path still wins. */
int clim_resolve_save_path_in(const char *explicit_path, const char *rom_path,
                              const char *save_dir, char *out, size_t n);

/* explicit, else configured, else <data dir>/climatrol.bin. The file does not
 * have to exist. 0 only when out is too small or no directory is known. */
int clim_resolve_rom_path(const char *explicit_path, const char *configured, char *out, size_t n);

/* 1 when path is a regular file of 8192 or 16384 bytes. */
int clim_save_file_ok(const char *path);

/* Copy an 8 KB or 16 KB save onto dst. The source is not deleted. 1 on success. */
int clim_copy_save_file(const char *src, const char *dst);

#endif
