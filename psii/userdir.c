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

#if !defined(__ANDROID__) && !defined(PSII_SWITCH)
static int join_dir(char *out, size_t n, const char *env_name, const char *home_tail) {
    const char *env = getenv(env_name);
    int wrote;
    if (env && env[0]) wrote = snprintf(out, n, "%s/psii-recomp", env);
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

void psii_set_storage_root(const char *path) {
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

int psii_data_dir(char *out, size_t n) { return android_dir(out, n); }
int psii_config_dir(char *out, size_t n) { return android_dir(out, n); }
#elif defined(PSII_SWITCH)
/* The SD card: sdmc:/switch/psii holds the ROM, save, config and mods. */
int psii_data_dir(char *out, size_t n) {
    int w = snprintf(out, n, "/switch/psii");
    return w > 0 && (size_t)w < n;
}
int psii_config_dir(char *out, size_t n) { return psii_data_dir(out, n); }
#else
int psii_data_dir(char *out, size_t n) {
    return join_dir(out, n, "XDG_DATA_HOME", ".local/share/psii-recomp");
}

int psii_config_dir(char *out, size_t n) {
    return join_dir(out, n, "XDG_CONFIG_HOME", ".config/psii-recomp");
}
#endif

int psii_mkdir_p(const char *path) {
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
#ifdef PSII_SWITCH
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
#ifdef PSII_SWITCH
    char bak[4200];
    int w = snprintf(bak, sizeof bak, "%s.bak", path);
    if (w > 0 && (size_t)w < sizeof bak && access(path, F_OK) != 0) rename(bak, path);
#else
    (void)path;
#endif
}

int psii_write_atomic(const char *path, const void *data, size_t n) {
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

/* A small side file (the slot dates): copied when it is there, silently left otherwise. */
static void copy_file_once(const char *src, const char *dst) {
    char buf[4096];
    FILE *f = fopen(src, "rb");
    if (!f) return;
    size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    if (n && n < sizeof buf) psii_write_atomic(dst, buf, n);
}

static int copy_save_once(const char *src, const char *dst) {
    FILE *f = fopen(src, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long len = ftell(f);
    if (len != 8192 && len != 16384) {
        fclose(f);
        fprintf(stderr, "%s: not an 8 KB or 16 KB save, left where it is\n", src);
        return 0;
    }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
    uint8_t *buf = malloc((size_t)len);
    if (!buf || fread(buf, 1, (size_t)len, f) != (size_t)len) {
        fprintf(stderr, "could not read %s\n", src);
        free(buf);
        fclose(f);
        return 0;
    }
    fclose(f);
    int ok = psii_write_atomic(dst, buf, (size_t)len);
    free(buf);
    if (!ok) {
        fprintf(stderr, "could not copy %s to %s\n", src, dst);
        return 0;
    }
    fprintf(stderr, "copied %s to %s\n", src, dst);
    return 1;
}

int psii_save_file_ok(const char *path) {
    if (!path || !path[0]) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long len = ftell(f);
    fclose(f);
    return len == 8192 || len == 16384;
}

int psii_copy_save_file(const char *src, const char *dst) {
    if (!psii_save_file_ok(src) || !dst || !dst[0]) return 0;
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
    int ok = psii_write_atomic(dst, buf, (size_t)len);
    free(buf);
    return ok;
}

/* dir/PSII_SAVE_NAME into out. When it is missing and dir/psii.sram exists, that is copied to it, with its
 * slot dates; neither file is ever written over or removed. 1: the save is there. 0: not yet. -1: too long. */
static int seed_save(const char *dir, char *out, size_t n) {
    char old[4096], from[4200], to[4200];
    int w = snprintf(out, n, "%s/" PSII_SAVE_NAME, dir);
    if (w < 0 || (size_t)w >= n) return -1;
    restore_backup(out);
    if (access(out, F_OK) == 0) return 1;
    w = snprintf(old, sizeof old, "%s/" PSII_OLD_SAVE_NAME, dir);
    if (w < 0 || (size_t)w >= sizeof old || access(old, F_OK) != 0) return 0;
    if (!copy_save_once(old, out)) return 0;
    snprintf(from, sizeof from, "%s.times", old);
    snprintf(to, sizeof to, "%s.times", out);
    if (access(to, F_OK) != 0) copy_file_once(from, to);
    return 1;
}

static int default_save_path(const char *rom_path, char *out, size_t n) {
    char dir[4096];
    char legacy[4096];
    if (!rom_path) return 0;
    if (!psii_data_dir(dir, sizeof dir)) {
#ifdef __ANDROID__
        fprintf(stderr, "no app storage directory; saving next to the ROM\n");
#else
        fprintf(stderr, "HOME is not set; saving next to the ROM\n");
#endif
        int wrote = snprintf(out, n, "%s.sram", rom_path);
        return wrote > 0 && (size_t)wrote < n;
    }
    if (psii_mkdir_p(dir) != 0) {
        fprintf(stderr, "cannot create %s (%s); saving next to the ROM\n", dir, strerror(errno));
        int wrote = snprintf(out, n, "%s.sram", rom_path);
        return wrote > 0 && (size_t)wrote < n;
    }
    int seeded = seed_save(dir, out, n);
    if (seeded < 0) return 0;
    if (seeded) return 1;
    int wrote = snprintf(legacy, sizeof legacy, "%s.sram", rom_path);
    if (wrote > 0 && (size_t)wrote < sizeof legacy && access(legacy, F_OK) == 0)
        copy_save_once(legacy, out);
    return 1;
}

int psii_resolve_save_path(const char *explicit_path, const char *rom_path, char *out, size_t n) {
    return psii_resolve_save_path_in(explicit_path, rom_path, NULL, out, n);
}

int psii_resolve_save_path_in(const char *explicit_path, const char *rom_path,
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
        if (psii_mkdir_p(save_dir) != 0) {
            fprintf(stderr, "cannot create %s (%s); using the default save folder\n",
                    save_dir, strerror(errno));
        } else {
            return seed_save(save_dir, out, n) >= 0;
        }
    }
#endif
    return default_save_path(rom_path, out, n);
}

int psii_resolve_rom_path(const char *explicit_path, const char *configured, char *out, size_t n) {
    const char *pick = NULL;
    if (explicit_path && explicit_path[0]) pick = explicit_path;
    else if (configured && configured[0]) pick = configured;
    if (pick) {
        int wrote = snprintf(out, n, "%s", pick);
        return wrote > 0 && (size_t)wrote < n;
    }
    char dir[4096];
    if (!psii_data_dir(dir, sizeof dir)) return 0;
    int wrote = snprintf(out, n, "%s/psii.bin", dir);
    return wrote > 0 && (size_t)wrote < n;
}
