/* Installed music packs and translation patches, under the data directory.
 * Nothing here is shipped. A pack is something the player added. */
#include "mods.h"
#include "patch.h"
#include "userdir.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

#define ZIP_MAX_FILES 64
#define ZIP_MAX_FILE (16u * 1024u * 1024u)
#define ZIP_MAX_TOTAL (64u * 1024u * 1024u)

static void say(char *err, size_t n, const char *s) {
    if (err && n) snprintf(err, n, "%s", s);
}

static int mods_root(char *out, size_t n) {
    char data[4096];
    if (!psii_data_dir(data, sizeof data)) return 0;
    int w = snprintf(out, n, "%s/mods", data);
    return w > 0 && (size_t)w < n;
}

static int kind_dir(int kind, char *out, size_t n) {
    char root[4096];
    if (!mods_root(root, sizeof root)) return 0;
    int w = snprintf(out, n, "%s/%s", root, kind == 0 ? "music" : "xlat");
    return w > 0 && (size_t)w < n;
}

static int name_ok(const char *s) {
    size_t n = strlen(s);
    if (!n || n >= PSII_MOD_NAME) return 0;
    if (!strcmp(s, ".") || !strcmp(s, "..")) return 0;
    if (strchr(s, '/') || strchr(s, '\\')) return 0;
    for (const char *p = s; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (!(isalnum(c) || c == '-' || c == '_' || c == '.' || c == ' ')) return 0;
    }
    return 1;
}

static int ends_with(const char *s, const char *suf) {
    size_t n = strlen(s), m = strlen(suf);
    return n >= m && !strcmp(s + n - m, suf);
}

int psii_mods_list(int kind, char names[][PSII_MOD_NAME], int max) {
    if (!names || max <= 0) return 0;
    char dir[4096];
    if (!kind_dir(kind, dir, sizeof dir)) return 0;
    DIR *d = opendir(dir);
    if (!d) return 0;
    int n = 0;
    struct dirent *ent;
    while ((ent = readdir(d)) && n < max) {
        if (!name_ok(ent->d_name)) continue;
        char path[4200];
        snprintf(path, sizeof path, "%s/%s", dir, ent->d_name);
        struct stat st;
        if (stat(path, &st) != 0) continue;
        if (kind == 0) {
            if (!S_ISDIR(st.st_mode)) continue;
        } else if (!S_ISREG(st.st_mode) ||
                   !(ends_with(ent->d_name, ".ips") || ends_with(ent->d_name, ".bps") ||
                     ends_with(ent->d_name, ".IPS") || ends_with(ent->d_name, ".BPS"))) {
            continue;
        }
        snprintf(names[n], PSII_MOD_NAME, "%s", ent->d_name);
        n++;
    }
    closedir(d);
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            if (strcmp(names[j], names[i]) < 0) {
                char tmp[PSII_MOD_NAME];
                memcpy(tmp, names[i], PSII_MOD_NAME);
                memcpy(names[i], names[j], PSII_MOD_NAME);
                memcpy(names[j], tmp, PSII_MOD_NAME);
            }
        }
    }
    return n;
}

static int pack_path(int kind, const char *id, char *out, size_t n) {
    if (!name_ok(id)) return 0;
    char dir[4096];
    if (!kind_dir(kind, dir, sizeof dir)) return 0;
    int w = snprintf(out, n, "%s/%s", dir, id);
    if (w < 0 || (size_t)w >= n) return 0;
    struct stat st;
    if (stat(out, &st) != 0) return 0;
    if (kind == 0 && !S_ISDIR(st.st_mode)) return 0;
    if (kind != 0 && !S_ISREG(st.st_mode)) return 0;
    return 1;
}

int psii_mods_music_path(const char *id, char *out, size_t n) { return pack_path(0, id, out, n); }
int psii_mods_xlat_path(const char *id, char *out, size_t n) { return pack_path(1, id, out, n); }

static uint16_t ru16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t ru32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int inflate_raw(const uint8_t *src, size_t sn, uint8_t *dst, size_t dn) {
    z_stream z;
    memset(&z, 0, sizeof z);
    if (inflateInit2(&z, -15) != Z_OK) return 0;
    z.next_in = (Bytef *)src;
    z.avail_in = (uInt)sn;
    z.next_out = dst;
    z.avail_out = (uInt)dn;
    int rc = inflate(&z, Z_FINISH);
    inflateEnd(&z);
    return rc == Z_STREAM_END && z.total_out == dn;
}

static int wanted_entry(const char *name) {
    const char *base = strrchr(name, '/');
    base = base ? base + 1 : name;
    if (!base[0]) return 0;
    if (!name_ok(base) && strchr(base, ' ')) return 0;
    return ends_with(base, ".wav") || ends_with(base, ".WAV") || !strcmp(base, "music.ini");
}

static const char *base_name(const char *name) {
    const char *b = strrchr(name, '/');
    return b ? b + 1 : name;
}

static int rm_rf(const char *path) {
    struct stat st;
    if (lstat(path, &st) != 0) return 0;
    if (S_ISDIR(st.st_mode)) {
        DIR *d = opendir(path);
        if (!d) return -1;
        struct dirent *ent;
        while ((ent = readdir(d))) {
            if (!strcmp(ent->d_name, ".") || !strcmp(ent->d_name, "..")) continue;
            char child[4200];
            snprintf(child, sizeof child, "%s/%s", path, ent->d_name);
            if (rm_rf(child) != 0) { closedir(d); return -1; }
        }
        closedir(d);
        return rmdir(path) == 0 ? 0 : -1;
    }
    return unlink(path) == 0 ? 0 : -1;
}

static int write_file(const char *path, const void *data, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(data, 1, n, f) == n;
    fclose(f);
    return ok;
}

static int unpack_zip(const uint8_t *z, size_t zn, const char *dest, char *err, size_t err_n) {
    size_t i = 0;
    int files = 0;
    size_t total = 0;
    int wavs = 0;
    while (i + 30 <= zn) {
        if (ru32(z + i) != 0x04034b50u) break;
        uint16_t flags = ru16(z + i + 6);
        uint16_t method = ru16(z + i + 8);
        uint32_t comp = ru32(z + i + 18);
        uint32_t raw = ru32(z + i + 22);
        uint16_t namelen = ru16(z + i + 26);
        uint16_t extra = ru16(z + i + 28);
        if (i + 30 + namelen + extra > zn) { say(err, err_n, "That archive is damaged."); return 0; }
        char name[256];
        if (namelen >= sizeof name) { say(err, err_n, "That archive has a file this port will not take."); return 0; }
        memcpy(name, z + i + 30, namelen);
        name[namelen] = 0;
        size_t data = i + 30 + namelen + extra;
        if (flags & 1) { say(err, err_n, "That archive is encrypted."); return 0; }
        if (flags & 8) { say(err, err_n, "That archive leaves its sizes until the end. Pack it again."); return 0; }
        if (data + comp > zn) { say(err, err_n, "That archive is damaged."); return 0; }
        int keep = name[namelen ? namelen - 1 : 0] != '/' && wanted_entry(name);
        if (keep) {
            if (strchr(name, '\\') || strstr(name, "..")) {
                say(err, err_n, "That archive has a file this port will not take.");
                return 0;
            }
            if (raw > ZIP_MAX_FILE || total + raw > ZIP_MAX_TOTAL || files >= ZIP_MAX_FILES) {
                say(err, err_n, "That archive is too large.");
                return 0;
            }
            uint8_t *buf = malloc(raw ? raw : 1);
            if (!buf) { say(err, err_n, "That archive could not be unpacked."); return 0; }
            int ok = 0;
            if (method == 0 && comp == raw) { memcpy(buf, z + data, raw); ok = 1; }
            else if (method == 8) ok = inflate_raw(z + data, comp, buf, raw);
            else { free(buf); say(err, err_n, "That archive uses a compression this port does not read."); return 0; }
            if (!ok) { free(buf); say(err, err_n, "That archive is damaged."); return 0; }
            char path[4200];
            snprintf(path, sizeof path, "%s/%s", dest, base_name(name));
            if (!write_file(path, buf, raw)) { free(buf); say(err, err_n, "That archive could not be unpacked."); return 0; }
            free(buf);
            files++;
            total += raw;
            if (ends_with(base_name(name), ".wav") || ends_with(base_name(name), ".WAV")) wavs++;
        }
        i = data + comp;
    }
    if (!wavs) { say(err, err_n, "That archive has no WAV files."); return 0; }
    return 1;
}

static void stem(const char *path, char *out, size_t n) {
    const char *b = strrchr(path, '/');
    b = b ? b + 1 : path;
    snprintf(out, n, "%s", b);
    char *dot = strrchr(out, '.');
    if (dot && dot != out) *dot = 0;
    for (char *p = out; *p; p++)
        if (!(isalnum((unsigned char)*p) || *p == '-' || *p == '_' || *p == ' ')) *p = '_';
    if (!out[0]) snprintf(out, n, "pack");
}

static uint8_t *read_all(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long len = ftell(f);
    if (len < 0 || (size_t)len > ZIP_MAX_TOTAL) { fclose(f); return NULL; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    uint8_t *b = malloc((size_t)len + 1);
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) { free(b); fclose(f); return NULL; }
    fclose(f);
    *n = (size_t)len;
    return b;
}

int psii_mods_install_music(const char *src, char *id_out, size_t id_n, char *err, size_t err_n) {
    if (id_out && id_n) id_out[0] = 0;
    char dir[4096];
    if (!kind_dir(0, dir, sizeof dir) || psii_mkdir_p(dir) != 0) {
        say(err, err_n, "The music folder could not be created.");
        return 0;
    }
    char id[PSII_MOD_NAME];
    stem(src, id, sizeof id);
    if (!name_ok(id)) { say(err, err_n, "That file's name cannot be used."); return 0; }
    char dest[4200];
    snprintf(dest, sizeof dest, "%s/%s", dir, id);
    size_t n = 0;
    uint8_t *b = read_all(src, &n);
    if (!b) { say(err, err_n, "That file could not be read."); return 0; }
    int zip = n >= 4 && b[0] == 'P' && b[1] == 'K';
    int wav = n >= 12 && !memcmp(b, "RIFF", 4);
    if (!zip && !wav) {
        free(b);
        say(err, err_n, "Choose a .zip of WAVs, or one .wav file.");
        return 0;
    }
    rm_rf(dest);
    if (psii_mkdir_p(dest) != 0) { free(b); say(err, err_n, "The music folder could not be created."); return 0; }
    int ok = 0;
    if (zip) ok = unpack_zip(b, n, dest, err, err_n);
    else {
        char path[4200];
        const char *leaf = base_name(src);
        if (!wanted_entry(leaf)) leaf = "song.wav";
        snprintf(path, sizeof path, "%s/%s", dest, base_name(leaf));
        ok = write_file(path, b, n);
        if (!ok) say(err, err_n, "That file could not be copied.");
    }
    free(b);
    if (!ok) { rm_rf(dest); return 0; }
    if (id_out && id_n) snprintf(id_out, id_n, "%s", id);
    return 1;
}

int psii_mods_install_xlat(const char *src, const char *rom_path, char *id_out, size_t id_n,
                           char *err, size_t err_n) {
    if (id_out && id_n) id_out[0] = 0;
    if (!rom_path || !rom_path[0]) {
        say(err, err_n, "Choose a ROM first.");
        return 0;
    }
    uint8_t *patched = NULL;
    if (!psii_patch_file(rom_path, src, &patched, err, err_n)) return 0;
    free(patched);
    char dir[4096];
    if (!kind_dir(1, dir, sizeof dir) || psii_mkdir_p(dir) != 0) {
        say(err, err_n, "The translation folder could not be created.");
        return 0;
    }
    const char *leaf = base_name(src);
    if (!name_ok(leaf) || !(ends_with(leaf, ".ips") || ends_with(leaf, ".bps") ||
                            ends_with(leaf, ".IPS") || ends_with(leaf, ".BPS"))) {
        say(err, err_n, "Choose an .ips or .bps patch.");
        return 0;
    }
    size_t n = 0;
    uint8_t *b = read_all(src, &n);
    if (!b) { say(err, err_n, "That file could not be read."); return 0; }
    char dest[4200];
    snprintf(dest, sizeof dest, "%s/%s", dir, leaf);
    int ok = write_file(dest, b, n);
    free(b);
    if (!ok) { say(err, err_n, "That file could not be copied."); return 0; }
    if (id_out && id_n) snprintf(id_out, id_n, "%s", leaf);
    return 1;
}
