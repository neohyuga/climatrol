#include "settings.h"
#include "userdir.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *trim(char *s) {
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    char *end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
        *--end = 0;
    return s;
}

static int parse_int(const char *s, int *out) {
    if (!s || !s[0]) return 0;
    char *end = NULL;
    long n = strtol(s, &end, 10);
    if (end == s || *end || n < -1000000 || n > 1000000) return 0;
    *out = (int)n;
    return 1;
}

int psii_mult_ok(int n) {
    return n == 1 || n == 2 || n == 3 || n == 4 || n == 8;
}

const char *psii_wide_name(int mode) {
    if (mode == PSII_WIDE_16_9) return "16:9";
    if (mode == PSII_WIDE_21_9) return "21:9";
    if (mode == PSII_WIDE_OFF) return "off";
    return NULL;
}

int psii_wide_from_name(const char *s) {
    if (!s) return -1;
    if (!strcmp(s, "off")) return PSII_WIDE_OFF;
    if (!strcmp(s, "16:9")) return PSII_WIDE_16_9;
    if (!strcmp(s, "21:9")) return PSII_WIDE_21_9;
    return -1;
}

void psii_launcher_cfg_default(PsiiLauncherCfg *c) {
    memset(c, 0, sizeof *c);
    psii_window_default(&c->win);
    c->widescreen = PSII_WIDE_OFF;
    c->modern_menus = 0;
    c->exp_mult = 1;
    c->mst_mult = 1;
}

static int path_ok(const char *s) {
    size_t n = strlen(s);
    if (n >= PSII_CFG_PATH) return 0;
    if (strchr(s, '\n') || strchr(s, '\r')) return 0;
    return 1;
}

static void apply_key(PsiiLauncherCfg *c, const char *key, const char *val) {
    int n;
    int wide = psii_wide_from_name(val);
    if (!strcmp(key, "widescreen")) {
        if (wide >= 0) c->widescreen = wide;
        return;
    }
    if (!strcmp(key, "modern_menus")) {
        if (!strcmp(val, "0") || !strcmp(val, "1")) c->modern_menus = val[0] - '0';
        return;
    }
    if (!strcmp(key, "rom_path")) {
        if (path_ok(val)) snprintf(c->rom_path, sizeof c->rom_path, "%s", val);
        return;
    }
    if (!strcmp(key, "save_dir")) {
        if (path_ok(val)) snprintf(c->save_dir, sizeof c->save_dir, "%s", val);
        return;
    }
    if (!strcmp(key, "exp_mult") || !strcmp(key, "mst_mult")) {
        if (parse_int(val, &n) && psii_mult_ok(n)) {
            if (!strcmp(key, "exp_mult")) c->exp_mult = n;
            else c->mst_mult = n;
        }
        return;
    }
    if (!strcmp(key, "music_on") || !strcmp(key, "xlat_on")) {
        if (parse_int(val, &n) && (n == 0 || n == 1)) {
            if (!strcmp(key, "music_on")) c->music_on = n;
            else c->xlat_on = n;
        }
        return;
    }
    if (!strcmp(key, "music_pack")) {
        if (path_ok(val)) snprintf(c->music_pack, sizeof c->music_pack, "%s", val);
        return;
    }
    if (!strcmp(key, "xlat_patch")) {
        if (path_ok(val)) snprintf(c->xlat_patch, sizeof c->xlat_patch, "%s", val);
        return;
    }
    if (!parse_int(val, &n)) return;
    if (!strcmp(key, "width") && n >= 320 && n <= 7680) c->win.width = n;
    else if (!strcmp(key, "height") && n >= 224 && n <= 4320) c->win.height = n;
    else if (!strcmp(key, "fullscreen") && (n == 0 || n == 1)) c->win.fullscreen = n;
    else if (!strcmp(key, "integer_scale") && (n == 0 || n == 1)) c->win.integer_scale = n;
    else if (!strcmp(key, "touch_opacity") && n >= 0 && n <= 100) c->win.touch_opacity = n;
}

void psii_launcher_cfg_load(PsiiLauncherCfg *c) {
    psii_launcher_cfg_default(c);
    char dir[4096], path[4096];
    if (!psii_config_dir(dir, sizeof dir)) return;
    int wrote = snprintf(path, sizeof path, "%s/config.ini", dir);
    if (wrote < 0 || (size_t)wrote >= sizeof path) return;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    char line[4096];
    while (fgets(line, sizeof line, f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            int ch;
            while ((ch = fgetc(f)) != EOF && ch != '\n') {}
            continue;
        }
        char *s = trim(line);
        if (!s[0] || s[0] == '#') continue;
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = 0;
        apply_key(c, trim(s), trim(eq + 1));
    }
    fclose(f);
}

int psii_launcher_cfg_save(const PsiiLauncherCfg *c) {
    char dir[4096], path[4096];
    char body[PSII_CFG_PATH * 4 + 1024];
    const char *wide = psii_wide_name(c->widescreen);
    if (!wide) wide = "off";
    int exp = psii_mult_ok(c->exp_mult) ? c->exp_mult : 1;
    int mst = psii_mult_ok(c->mst_mult) ? c->mst_mult : 1;
    if (!psii_config_dir(dir, sizeof dir) || psii_mkdir_p(dir) != 0) return 0;
    int wrote = snprintf(path, sizeof path, "%s/config.ini", dir);
    if (wrote < 0 || (size_t)wrote >= sizeof path) return 0;
    wrote = snprintf(body, sizeof body,
                     "width=%d\nheight=%d\nfullscreen=%d\ninteger_scale=%d\ntouch_opacity=%d\n"
                     "widescreen=%s\nrom_path=%s\nsave_dir=%s\nexp_mult=%d\nmst_mult=%d\n"
                     "music_on=%d\nmusic_pack=%s\nxlat_on=%d\nxlat_patch=%s\nmodern_menus=%d\n",
                     c->win.width, c->win.height, c->win.fullscreen ? 1 : 0,
                     c->win.integer_scale ? 1 : 0, c->win.touch_opacity,
                     wide, c->rom_path, c->save_dir, exp, mst,
                     c->music_on ? 1 : 0, c->music_pack, c->xlat_on ? 1 : 0, c->xlat_patch,
                     c->modern_menus ? 1 : 0);
    if (wrote < 0 || (size_t)wrote >= sizeof body) return 0;
    return psii_write_atomic(path, body, (size_t)wrote);
}
