#define _DEFAULT_SOURCE
#include "userdir.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int mkdir_one(const char *path) {
    if (mkdir(path, 0755) == 0) return 0;
    if (errno != EEXIST) return -1;
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) return -1;
    return 0;
}

#if !defined(__ANDROID__) && !defined(CLIM_SWITCH)
static int join_dir(char *out, size_t n, const char *env_name, const char *home_tail) {
    const char *env = getenv(env_name);
    int wrote;
    if (env && env[0]) wrote = snprintf(out, n, "%s/climatrol", env);
    else {
        const char *home = getenv("HOME");
        if (!home || !home[0]) return 0;
        wrote = snprintf(out, n, "%s/%s", home, home_tail);
    }
    return wrote > 0 && (size_t)wrote < n;
}
#endif

#ifdef __ANDROID__
static char storage_root[4096];

void clim_set_storage_root(const char *path) {
    storage_root[0] = 0;
    if (!path || !path[0]) return;
    int wrote = snprintf(storage_root, sizeof storage_root, "%s", path);
    if (wrote < 0 || (size_t)wrote >= sizeof storage_root) storage_root[0] = 0;
}

static int android_dir(char *out, size_t n) {
    if (!storage_root[0]) return 0;
    int wrote = snprintf(out, n, "%s", storage_root);
    return wrote > 0 && (size_t)wrote < n;
}

int clim_data_dir(char *out, size_t n) { return android_dir(out, n); }
int clim_config_dir(char *out, size_t n) { return android_dir(out, n); }
#elif defined(CLIM_SWITCH)
/* The SD card: sdmc:/switch/climatrol holds the ROM, save, config and mods. */
int clim_data_dir(char *out, size_t n) {
    int w = snprintf(out, n, "/switch/climatrol");
    return w > 0 && (size_t)w < n;
}
int clim_config_dir(char *out, size_t n) { return clim_data_dir(out, n); }
#else
int clim_data_dir(char *out, size_t n) {
    return join_dir(out, n, "XDG_DATA_HOME", ".local/share/climatrol");
}

int clim_config_dir(char *out, size_t n) {
    return join_dir(out, n, "XDG_CONFIG_HOME", ".config/climatrol");
}
#endif

int clim_mkdir_p(const char *path) {
    char buf[4096];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof buf) return -1;
    memcpy(buf, path, len + 1);
    for (char *p = buf + 1; *p; p++) {
        if (*p != '/') continue;
        *p = 0;
        if (mkdir_one(buf) != 0) return -1;
        *p = '/';
    }
    if (mkdir_one(buf) != 0) return -1;
    return 0;
}

/* tmp takes path's name. The Switch's filesystem will not rename onto a file that exists, so there the old
 * one is moved to path.bak first (and stays there); a crash between the two renames leaves path.bak, which
 * restore_backup puts back. 1 on success. */
static int replace_file(const char *tmp, const char *path) {
#ifdef CLIM_SWITCH
    char bak[4200];
    int w = snprintf(bak, sizeof bak, "%s.bak", path);
    if (w < 0 || (size_t)w >= sizeof bak) return 0;
    int had = access(path, F_OK) == 0;
    if (had) {
        remove(bak);
        if (rename(path, bak) != 0) return 0;
    }
    if (rename(tmp, path) == 0) return 1;
    if (had) rename(bak, path);
    return 0;
#else
    return rename(tmp, path) == 0;
#endif
}

static void restore_backup(const char *path) {
#ifdef CLIM_SWITCH
    char bak[4200];
    int w = snprintf(bak, sizeof bak, "%s.bak", path);
    if (w > 0 && (size_t)w < sizeof bak && access(path, F_OK) != 0) rename(bak, path);
#else
    (void)path;
#endif
}

int clim_write_atomic(const char *path, const void *data, size_t n) {
    char tmp[4096];
    char dir[4096];
    int wrote = snprintf(tmp, sizeof tmp, "%s.XXXXXX", path);
    if (wrote < 0 || (size_t)wrote >= sizeof tmp) return 0;
    int fd = mkstemp(tmp);
    if (fd < 0) return 0;
    FILE *f = fdopen(fd, "wb");
    if (!f) { close(fd); unlink(tmp); return 0; }
    int ok = fwrite(data, 1, n, f) == n;
    if (ok && fflush(f) != 0) ok = 0;
    if (ok && fsync(fileno(f)) != 0) ok = 0;
    if (fclose(f) != 0) ok = 0;
    if (!ok) { unlink(tmp); return 0; }
    if (!replace_file(tmp, path)) { unlink(tmp); return 0; }

    /* The new name is only durable once the directory entry itself is. */
    wrote = snprintf(dir, sizeof dir, "%s", path);
    if (wrote > 0 && (size_t)wrote < sizeof dir) {
        char *slash = strrchr(dir, '/');
        if (slash && slash != dir) *slash = 0;
        else memcpy(dir, ".", 2);
        int dfd = open(dir, O_RDONLY | O_DIRECTORY);
        if (dfd >= 0) { fsync(dfd); close(dfd); }
    }
    return 1;
}

int clim_save_file_ok(const char *path) {
    if (!path || !path[0]) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long len = ftell(f);
    fclose(f);
    return len == 8192 || len == 16384;
}

int clim_copy_save_file(const char *src, const char *dst) {
    if (!clim_save_file_ok(src) || !dst || !dst[0]) return 0;
    FILE *f = fopen(src, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long len = ftell(f);
    if ((len != 8192 && len != 16384) || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
    uint8_t *buf = malloc((size_t)len);
    if (!buf || fread(buf, 1, (size_t)len, f) != (size_t)len) {
        free(buf);
        fclose(f);
        return 0;
    }
    fclose(f);
    int ok = clim_write_atomic(dst, buf, (size_t)len);
    free(buf);
    return ok;
}

/* dir/CLIM_SAVE_NAME into out. 0 when it does not fit. */
static int save_in(const char *dir, char *out, size_t n) {
    int w = snprintf(out, n, "%s/" CLIM_SAVE_NAME, dir);
    if (w < 0 || (size_t)w >= n) return 0;
    restore_backup(out);
    return 1;
}

static int default_save_path(const char *rom_path, char *out, size_t n) {
    char dir[4096];
    if (!rom_path) return 0;
    if (!clim_data_dir(dir, sizeof dir)) {
#ifdef __ANDROID__
        fprintf(stderr, "no app storage directory; saving next to the ROM\n");
#else
        fprintf(stderr, "HOME is not set; saving next to the ROM\n");
#endif
    } else if (clim_mkdir_p(dir) != 0) {
        fprintf(stderr, "cannot create %s (%s); saving next to the ROM\n", dir, strerror(errno));
    } else {
        return save_in(dir, out, n);
    }
    int wrote = snprintf(out, n, "%s.sram", rom_path);
    return wrote > 0 && (size_t)wrote < n;
}

int clim_resolve_save_path(const char *explicit_path, const char *rom_path, char *out, size_t n) {
    return clim_resolve_save_path_in(explicit_path, rom_path, NULL, out, n);
}

int clim_resolve_save_path_in(const char *explicit_path, const char *rom_path,
                              const char *save_dir, char *out, size_t n) {
    if (explicit_path && explicit_path[0]) {
        int wrote = snprintf(out, n, "%s", explicit_path);
        return wrote > 0 && (size_t)wrote < n;
    }
#ifdef __ANDROID__
    /* Scoped storage: the save stays in the app files directory. */
    (void)save_dir;
#else
    if (save_dir && save_dir[0]) {
        if (clim_mkdir_p(save_dir) != 0) {
            fprintf(stderr, "cannot create %s (%s); using the default save folder\n",
                    save_dir, strerror(errno));
        } else {
            return save_in(save_dir, out, n);
        }
    }
#endif
    return default_save_path(rom_path, out, n);
}

int clim_resolve_rom_path(const char *explicit_path, const char *configured, char *out, size_t n) {
    const char *pick = NULL;
    if (explicit_path && explicit_path[0]) pick = explicit_path;
    else if (configured && configured[0]) pick = configured;
    if (pick) {
        int wrote = snprintf(out, n, "%s", pick);
        return wrote > 0 && (size_t)wrote < n;
    }
    char dir[4096];
    if (!clim_data_dir(dir, sizeof dir)) return 0;
    int wrote = snprintf(out, n, "%s/climatrol.bin", dir);
    return wrote > 0 && (size_t)wrote < n;
}
