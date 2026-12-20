/* Window config file: defaults, junk, flags, and the stage 9 keys.
 * Also the ROM and save paths those keys select. No window is opened. */
#include "settings.h"
#include "userdir.h"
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

static void expect_str(const char *name, const char *got, const char *want) {
    if (got && want && !strcmp(got, want)) return;
    fprintf(stderr, "FAIL %s: got \"%s\" want \"%s\"\n", name, got ? got : "(null)", want ? want : "(null)");
    fails++;
}

static int write_file(const char *path, const void *data, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(data, 1, n, f) == n;
    if (fclose(f) != 0) ok = 0;
    return ok;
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

    /* An old file, with only the stage 7 and 8 keys, still loads. */
    if (!write_cfg(tmpl, "width=800\nheight=600\nfullscreen=0\ninteger_scale=1\ntouch_opacity=70\n"))
        return 1;
    PsiiLauncherCfg cfg;
    psii_launcher_cfg_load(&cfg);
    expect("old w", cfg.win.width, 800);
    expect("old h", cfg.win.height, 600);
    expect("old fs", cfg.win.fullscreen, 0);
    expect("old int", cfg.win.integer_scale, 1);
    expect("old opacity", cfg.win.touch_opacity, 70);
    expect("old wide", cfg.widescreen, PSII_WIDE_OFF);
    expect("old modern menus", cfg.modern_menus, 0);
    expect_str("old rom", cfg.rom_path, "");
    expect_str("old save", cfg.save_dir, "");
    expect("old exp", cfg.exp_mult, 1);
    expect("old mst", cfg.mst_mult, 1);

    if (!write_cfg(tmpl,
                   "widescreen=nope\nwidescreen=21:9\nrom_path=/tmp/psii-one.bin\n"
                   "save_dir=/tmp/psii-saves\nexp_mult=3\nmst_mult=8\n"
                   "exp_mult=5\nmst_mult=0\nexp_mult=7\n"))
        return 1;
    psii_launcher_cfg_load(&cfg);
    expect("junk wide kept", cfg.widescreen, PSII_WIDE_21_9);
    expect_str("rom path", cfg.rom_path, "/tmp/psii-one.bin");
    expect_str("save dir", cfg.save_dir, "/tmp/psii-saves");
    /* 5, 0, and 7 are not multipliers, so the earlier 3 and 8 stay. */
    expect("exp stays 3", cfg.exp_mult, 3);
    expect("mst stays 8", cfg.mst_mult, 8);

    if (!write_cfg(tmpl, "widescreen=wide\nexp_mult=nope\nmst_mult=9\nrom_path=\n")) return 1;
    psii_launcher_cfg_load(&cfg);
    expect("bad wide", cfg.widescreen, PSII_WIDE_OFF);
    expect("bad exp", cfg.exp_mult, 1);
    expect("bad mst", cfg.mst_mult, 1);
    expect_str("empty rom", cfg.rom_path, "");

    static const int mults[] = {1, 2, 3, 4, 8};
    for (int i = 0; i < 5; i++) {
        char text[64];
        snprintf(text, sizeof text, "exp_mult=%d\nmst_mult=%d\nwidescreen=16:9\n", mults[i], mults[4 - i]);
        if (!write_cfg(tmpl, text)) return 1;
        psii_launcher_cfg_load(&cfg);
        expect("each exp", cfg.exp_mult, mults[i]);
        expect("each mst", cfg.mst_mult, mults[4 - i]);
        expect("each wide", cfg.widescreen, PSII_WIDE_16_9);
    }

    cfg.win.width = 960;
    cfg.win.height = 672;
    cfg.win.fullscreen = 0;
    cfg.win.integer_scale = 0;
    cfg.win.touch_opacity = 65;
    cfg.widescreen = PSII_WIDE_16_9;
    cfg.modern_menus = 1;
    snprintf(cfg.rom_path, sizeof cfg.rom_path, "%s", "/games/psii.bin");
    snprintf(cfg.save_dir, sizeof cfg.save_dir, "%s", "/games/saves");
    cfg.exp_mult = 4;
    cfg.mst_mult = 2;
    if (!psii_launcher_cfg_save(&cfg)) { fprintf(stderr, "FAIL cfg save\n"); return 1; }
    PsiiLauncherCfg back;
    psii_launcher_cfg_load(&back);
    expect("cfg w", back.win.width, 960);
    expect("cfg wide", back.widescreen, PSII_WIDE_16_9);
    expect("cfg modern menus", back.modern_menus, 1);
    expect_str("cfg rom", back.rom_path, "/games/psii.bin");
    expect_str("cfg save", back.save_dir, "/games/saves");
    expect("cfg exp", back.exp_mult, 4);
    expect("cfg mst", back.mst_mult, 2);

    /* Saving the window alone must not drop the new keys. */
    back.win.width = 1000;
    if (!psii_window_save(&back.win)) { fprintf(stderr, "FAIL window save\n"); return 1; }
    psii_launcher_cfg_load(&cfg);
    expect("kept w", cfg.win.width, 1000);
    expect("kept wide", cfg.widescreen, PSII_WIDE_16_9);
    expect("kept modern menus", cfg.modern_menus, 1);
    expect_str("kept rom", cfg.rom_path, "/games/psii.bin");
    expect("kept exp", cfg.exp_mult, 4);

    cfg.music_on = 1;
    cfg.xlat_on = 1;
    snprintf(cfg.music_pack, sizeof cfg.music_pack, "town");
    snprintf(cfg.xlat_patch, sizeof cfg.xlat_patch, "story.ips");
    if (!psii_launcher_cfg_save(&cfg)) { fprintf(stderr, "FAIL mod cfg save\n"); return 1; }
    psii_launcher_cfg_load(&back);
    expect("music on", back.music_on, 1);
    expect("xlat on", back.xlat_on, 1);
    expect_str("music pack", back.music_pack, "town");
    expect_str("xlat patch", back.xlat_patch, "story.ips");
    back.win.width = 1100;
    if (!psii_window_save(&back.win)) { fprintf(stderr, "FAIL window keeps mods\n"); return 1; }
    psii_launcher_cfg_load(&cfg);
    expect("mods kept w", cfg.win.width, 1100);
    expect("mods kept music", cfg.music_on, 1);
    expect_str("mods kept pack", cfg.music_pack, "town");
    expect_str("mods kept patch", cfg.xlat_patch, "story.ips");
    expect("mods kept exp", cfg.exp_mult, 4);

    char data_tmpl[] = "/tmp/psii-data-XXXXXX";
    char rom_tmpl[] = "/tmp/psii-rom-XXXXXX";
    char custom_tmpl[] = "/tmp/psii-custom-XXXXXX";
    if (!mkdtemp(data_tmpl) || !mkdtemp(rom_tmpl) || !mkdtemp(custom_tmpl)) return 1;
    setenv("XDG_DATA_HOME", data_tmpl, 1);
    char rom[512], legacy[512], custom_save[512], got[512];
    snprintf(rom, sizeof rom, "%s/game.bin", rom_tmpl);
    snprintf(legacy, sizeof legacy, "%s.sram", rom);
    if (!write_file(rom, "rom", 3)) return 1;
    char sram[8192];
    memset(sram, 0x5A, sizeof sram);
    if (!write_file(legacy, sram, sizeof sram)) return 1;

    if (!psii_resolve_rom_path(NULL, NULL, got, sizeof got)) return 1;
    char want_rom[512];
    snprintf(want_rom, sizeof want_rom, "%s/psii-recomp/psii.bin", data_tmpl);
    expect_str("default rom", got, want_rom);
    if (!psii_resolve_rom_path("/cli/psii.bin", "/cfg/psii.bin", got, sizeof got)) return 1;
    expect_str("cli rom", got, "/cli/psii.bin");
    if (!psii_resolve_rom_path(NULL, "/cfg/psii.bin", got, sizeof got)) return 1;
    expect_str("cfg rom path", got, "/cfg/psii.bin");
    if (!psii_resolve_rom_path("", "", got, sizeof got)) return 1;
    expect_str("blank rom", got, want_rom);

    if (!psii_resolve_save_path_in(NULL, rom, custom_tmpl, got, sizeof got)) return 1;
    snprintf(custom_save, sizeof custom_save, "%s/psii.sram", custom_tmpl);
    expect_str("custom save", got, custom_save);
    if (access(custom_save, F_OK) == 0) {
        fprintf(stderr, "FAIL custom save was created\n");
        fails++;
    }
    if (access(legacy, F_OK) != 0) {
        fprintf(stderr, "FAIL legacy save was removed\n");
        fails++;
    }
    if (!psii_resolve_save_path_in("/explicit/save.sram", rom, custom_tmpl, got, sizeof got)) return 1;
    expect_str("explicit save", got, "/explicit/save.sram");

    char def_save[512];
    snprintf(def_save, sizeof def_save, "%s/psii-recomp/psii.sram", data_tmpl);
    if (!psii_resolve_save_path(NULL, rom, got, sizeof got)) return 1;
    expect_str("default save", got, def_save);
    if (!psii_save_file_ok(def_save)) {
        fprintf(stderr, "FAIL default save was not copied\n");
        fails++;
    }
    if (!psii_save_file_ok(legacy)) {
        fprintf(stderr, "FAIL legacy save missing after copy\n");
        fails++;
    }
    if (!psii_copy_save_file(legacy, custom_save) || !psii_save_file_ok(custom_save)) {
        fprintf(stderr, "FAIL copy into the new folder\n");
        fails++;
    }
    if (!psii_save_file_ok(legacy)) {
        fprintf(stderr, "FAIL copy deleted the old save\n");
        fails++;
    }

    if (fails) return 1;
    fprintf(stderr, "window config ok\n");
    return 0;
}
