#include "settings.h"
#include "userdir.h"

#include <stddef.h>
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

const char *clim_wide_name(int mode) {
    if (mode == CLIM_WIDE_16_9) return "16:9";
    if (mode == CLIM_WIDE_21_9) return "21:9";
    if (mode == CLIM_WIDE_OFF) return "off";
    return NULL;
}

int clim_wide_from_name(const char *s) {
    if (!s) return -1;
    if (!strcmp(s, "off")) return CLIM_WIDE_OFF;
    if (!strcmp(s, "16:9")) return CLIM_WIDE_16_9;
    if (!strcmp(s, "21:9")) return CLIM_WIDE_21_9;
    return -1;
}

void clim_launcher_cfg_default(ClimLauncherCfg *c) {
    memset(c, 0, sizeof *c);
    clim_window_default(&c->win);
    c->widescreen = CLIM_WIDE_16_9;
}

static int path_ok(const char *s) {
    size_t n = strlen(s);
    if (n >= CLIM_CFG_PATH) return 0;
    if (strchr(s, '\n') || strchr(s, '\r')) return 0;
    return 1;
}

static void apply_key(ClimLauncherCfg *c, const char *key, const char *val) {
    int n;
    int wide = clim_wide_from_name(val);
    if (!strcmp(key, "widescreen")) {
        if (wide >= 0) c->widescreen = wide;
        return;
    }
    if (!strcmp(key, "battle_detail")) {
        if (parse_int(val, &n) && (n == 0 || n == 1)) c->battle_detail = n;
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
    if (!strcmp(key, "music_on")) {
        if (parse_int(val, &n) && (n == 0 || n == 1)) c->music_on = n;
        return;
    }
    if (!strcmp(key, "music_pack")) {
        if (path_ok(val)) snprintf(c->music_pack, sizeof c->music_pack, "%s", val);
        return;
    }
    if (!parse_int(val, &n)) return;
    if (!strcmp(key, "width") && n >= 320 && n <= 7680) c->win.width = n;
    else if (!strcmp(key, "height") && n >= 224 && n <= 4320) c->win.height = n;
    else if (!strcmp(key, "fullscreen") && (n == 0 || n == 1)) c->win.fullscreen = n;
    else if (!strcmp(key, "integer_scale") && (n == 0 || n == 1)) c->win.integer_scale = n;
    else if (!strcmp(key, "swap_buttons") && (n == 0 || n == 1)) c->win.swap_buttons = n;
    else if (!strcmp(key, "touch_opacity") && n >= 0 && n <= 100) c->win.touch_opacity = n;
}

void clim_launcher_cfg_load(ClimLauncherCfg *c) {
    clim_launcher_cfg_default(c);
    char dir[4096], path[4096];
    if (!clim_config_dir(dir, sizeof dir)) return;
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

int clim_launcher_cfg_save(const ClimLauncherCfg *c) {
    char dir[4096], path[4096];
    char body[CLIM_CFG_PATH * 4 + 1024];
    const char *wide = clim_wide_name(c->widescreen);
    if (!wide) wide = "off";
    if (!clim_config_dir(dir, sizeof dir) || clim_mkdir_p(dir) != 0) return 0;
    int wrote = snprintf(path, sizeof path, "%s/config.ini", dir);
    if (wrote < 0 || (size_t)wrote >= sizeof path) return 0;
    wrote = snprintf(body, sizeof body,
                     "width=%d\nheight=%d\nfullscreen=%d\ninteger_scale=%d\ntouch_opacity=%d\nswap_buttons=%d\n"
                     "widescreen=%s\nbattle_detail=%d\nrom_path=%s\nsave_dir=%s\nmusic_on=%d\nmusic_pack=%s\n",
                     c->win.width, c->win.height, c->win.fullscreen ? 1 : 0,
                     c->win.integer_scale ? 1 : 0, c->win.touch_opacity,
                     c->win.swap_buttons ? 1 : 0,
                     wide, c->battle_detail ? 1 : 0, c->rom_path, c->save_dir, c->music_on ? 1 : 0, c->music_pack);
    if (wrote < 0 || (size_t)wrote >= sizeof body) return 0;
    return clim_write_atomic(path, body, (size_t)wrote);
}
