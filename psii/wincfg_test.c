/* Window config file: defaults, junk, flags. No window is opened. */
#include "wincfg.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int fails;

static void expect(const char *name, int got, int want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got %d want %d\n", name, got, want);
    fails++;
}

static int write_cfg(const char *dir, const char *text) {
    char path[512];
    snprintf(path, sizeof path, "%s/psii-recomp", dir);
    if (mkdir(path, 0755) != 0 && errno != EEXIST) return 0;
    snprintf(path, sizeof path, "%s/psii-recomp/config.ini", dir);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fputs(text, f);
    return fclose(f) == 0;
}

int main(void) {
    char tmpl[] = "/tmp/psii-wincfg-XXXXXX";
    if (!mkdtemp(tmpl)) return 1;
    setenv("XDG_CONFIG_HOME", tmpl, 1);

    PsiiWindow w;
    psii_window_load(&w);
    expect("default w", w.width, 960);
    expect("default h", w.height, 672);
    expect("default fs", w.fullscreen, 0);
    expect("default int", w.integer_scale, 0);
    expect("default opacity", w.touch_opacity, 65);

    if (!write_cfg(tmpl, "this is junk\nwidth=nope\nheight=\nfullscreen=2\ninteger_scale=maybe\nwidth=319\n"))
        return 1;
    psii_window_load(&w);
    expect("junk w", w.width, 960);
    expect("junk h", w.height, 672);
    expect("junk fs", w.fullscreen, 0);
    expect("junk int", w.integer_scale, 0);
    expect("junk opacity", w.touch_opacity, 65);

    if (!write_cfg(tmpl, "# note\nwidth = 640\nheight=448\nfullscreen=1\ninteger_scale=1\nextra=9\ntouch_opacity=40\n"))
        return 1;
    psii_window_load(&w);
    expect("file w", w.width, 640);
    expect("file h", w.height, 448);
    expect("file fs", w.fullscreen, 1);
    expect("file int", w.integer_scale, 1);
    expect("file opacity", w.touch_opacity, 40);

    psii_window_apply(&w, 0, 4);
    expect("flag w", w.width, 1280);
    expect("flag h", w.height, 896);
    expect("flag fs", w.fullscreen, 0);
    expect("flag int", w.integer_scale, 1);
    psii_window_apply(&w, -1, 0);
    expect("keep w", w.width, 1280);
    expect("keep fs", w.fullscreen, 0);

    if (!psii_window_save(&w)) { fprintf(stderr, "FAIL save\n"); return 1; }
    PsiiWindow again;
    psii_window_load(&again);
    expect("round w", again.width, 1280);
    expect("round h", again.height, 896);
    expect("round fs", again.fullscreen, 0);
    expect("round int", again.integer_scale, 1);
    expect("round opacity", again.touch_opacity, 40);

    if (!write_cfg(tmpl, "fullscreen=1\n")) return 1;
    psii_window_load(&w);
    expect("only fs w", w.width, 960);
    expect("only fs", w.fullscreen, 1);
    expect("only fs opacity", w.touch_opacity, 65);

    if (fails) return 1;
    fprintf(stderr, "window config ok\n");
    return 0;
}
