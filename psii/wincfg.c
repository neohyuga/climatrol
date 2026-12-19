#include "wincfg.h"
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

void psii_window_default(PsiiWindow *w) {
    w->width = 960;
    w->height = 672;
    w->fullscreen = 0;
    w->integer_scale = 0;
    w->touch_opacity = 65;
}

static void apply_key(PsiiWindow *w, const char *key, const char *val) {
    int n;
    if (!parse_int(val, &n)) return;
    if (!strcmp(key, "width") && n >= 320 && n <= 7680) w->width = n;
    else if (!strcmp(key, "height") && n >= 224 && n <= 4320) w->height = n;
    else if (!strcmp(key, "fullscreen") && (n == 0 || n == 1)) w->fullscreen = n;
    else if (!strcmp(key, "integer_scale") && (n == 0 || n == 1)) w->integer_scale = n;
    else if (!strcmp(key, "touch_opacity") && n >= 0 && n <= 100) w->touch_opacity = n;
}

void psii_window_load(PsiiWindow *w) {
    psii_window_default(w);
    char dir[4096], path[4096];
    if (!psii_config_dir(dir, sizeof dir)) return;
    int wrote = snprintf(path, sizeof path, "%s/config.ini", dir);
    if (wrote < 0 || (size_t)wrote >= sizeof path) return;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') {}
            continue;
        }
        char *s = trim(line);
        if (!s[0] || s[0] == '#') continue;
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = 0;
        apply_key(w, trim(s), trim(eq + 1));
    }
    fclose(f);
}

int psii_window_save(const PsiiWindow *w) {
    char dir[4096], path[4096], body[128];
    if (!psii_config_dir(dir, sizeof dir) || psii_mkdir_p(dir) != 0) return 0;
    int wrote = snprintf(path, sizeof path, "%s/config.ini", dir);
    if (wrote < 0 || (size_t)wrote >= sizeof path) return 0;
    wrote = snprintf(body, sizeof body,
                     "width=%d\nheight=%d\nfullscreen=%d\ninteger_scale=%d\ntouch_opacity=%d\n",
                     w->width, w->height, w->fullscreen ? 1 : 0, w->integer_scale ? 1 : 0,
                     w->touch_opacity);
    if (wrote < 0 || (size_t)wrote >= sizeof body) return 0;
    return psii_write_atomic(path, body, (size_t)wrote);
}

void psii_window_apply(PsiiWindow *w, int fullscreen_flag, int scale) {
    if (fullscreen_flag == 0 || fullscreen_flag == 1) w->fullscreen = fullscreen_flag;
    if (scale >= 1 && scale <= 8) {
        w->width = 320 * scale;
        w->height = 224 * scale;
    }
}
