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
    expect("old wide", cfg.widescreen, PSII_WIDE_16_9);
    expect_str("old rom", cfg.rom_path, "");
    expect_str("old save", cfg.save_dir, "");

    /* A config.ini written by an earlier build: the keys of removed features are ignored. */
    if (!write_cfg(tmpl,
                   "widescreen=off\nrom_path=/tmp/psii-one.bin\nsave_dir=/tmp/psii-saves\nexp_mult=4\n"
                   "mst_mult=8\nmusic_on=1\nmusic_pack=town\nxlat_on=1\nxlat_patch=story.bps\nmodern_menus=1\n"
                   "new_walk=1\nnew_center=0\nnew_battle_speed=5\nsomething=else\ntouch_opacity=40\n"))
        return 1;
    psii_launcher_cfg_load(&cfg);
    expect("kept off", cfg.widescreen, PSII_WIDE_OFF);
    expect_str("rom path", cfg.rom_path, "/tmp/psii-one.bin");
    expect_str("save dir", cfg.save_dir, "/tmp/psii-saves");
    expect("music on", cfg.music_on, 1);
    expect_str("music pack", cfg.music_pack, "town");
    expect("opacity after unknown keys", cfg.win.touch_opacity, 40);

    if (!write_cfg(tmpl, "widescreen=nope\nwidescreen=21:9\nwidescreen=wide\nrom_path=\n")) return 1;
    psii_launcher_cfg_load(&cfg);
    expect("junk wide kept", cfg.widescreen, PSII_WIDE_21_9);
    expect_str("empty rom", cfg.rom_path, "");

    cfg.win.width = 960;
    cfg.win.height = 672;
    cfg.win.fullscreen = 0;
    cfg.win.integer_scale = 0;
    cfg.win.touch_opacity = 65;
    cfg.widescreen = PSII_WIDE_16_9;
    cfg.music_on = 1;
    snprintf(cfg.music_pack, sizeof cfg.music_pack, "town");
    snprintf(cfg.rom_path, sizeof cfg.rom_path, "%s", "/games/psii.bin");
    snprintf(cfg.save_dir, sizeof cfg.save_dir, "%s", "/games/saves");
    if (!psii_launcher_cfg_save(&cfg)) { fprintf(stderr, "FAIL cfg save\n"); return 1; }
    PsiiLauncherCfg back;
    psii_launcher_cfg_load(&back);
    expect("cfg w", back.win.width, 960);
    expect("cfg wide", back.widescreen, PSII_WIDE_16_9);
    expect("cfg music on", back.music_on, 1);
    expect_str("cfg pack", back.music_pack, "town");
    expect_str("cfg rom", back.rom_path, "/games/psii.bin");
    expect_str("cfg save", back.save_dir, "/games/saves");

    /* Saving the window alone must not drop the new keys. */
    back.win.width = 1000;
    if (!psii_window_save(&back.win)) { fprintf(stderr, "FAIL window save\n"); return 1; }
    psii_launcher_cfg_load(&cfg);
    expect("kept w", cfg.win.width, 1000);
    expect("kept wide", cfg.widescreen, PSII_WIDE_16_9);
    expect("kept music", cfg.music_on, 1);
    expect_str("kept pack", cfg.music_pack, "town");
    expect_str("kept rom", cfg.rom_path, "/games/psii.bin");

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
    snprintf(custom_save, sizeof custom_save, "%s/" PSII_SAVE_NAME, custom_tmpl);
    expect_str("custom save", got, custom_save);
    if (access(custom_save, F_OK) == 0) {
        fprintf(stderr, "FAIL custom save was created\n");
        fails++;
    }
    if (!psii_resolve_save_path_in("/explicit/save.sram", rom, custom_tmpl, got, sizeof got)) return 1;
    expect_str("explicit save", got, "/explicit/save.sram");

    /* no save yet, but a rom.sram beside the ROM: copied to the new name */
    char def_save[512], old_save[512], side[600];
    snprintf(def_save, sizeof def_save, "%s/psii-recomp/" PSII_SAVE_NAME, data_tmpl);
    snprintf(old_save, sizeof old_save, "%s/psii-recomp/psii.sram", data_tmpl);
    if (!psii_resolve_save_path(NULL, rom, got, sizeof got)) return 1;
    expect_str("default save", got, def_save);
    expect("copied from rom.sram", psii_save_file_ok(def_save), 1);
    expect("rom.sram kept", psii_save_file_ok(legacy), 1);
    expect("no psii.sram made", access(old_save, F_OK) == 0, 0);

    /* an earlier build's psii.sram wins over rom.sram, and its slot dates come with it */
    if (unlink(def_save) != 0) return 1;
    char old_bytes[8192], read_back[8192];
    memset(old_bytes, 0x33, sizeof old_bytes);
    if (!write_file(old_save, old_bytes, sizeof old_bytes)) return 1;
    snprintf(side, sizeof side, "%s.times", old_save);
    if (!write_file(side, "PSII1\n0 1700000000\n", 19)) return 1;
    if (!psii_resolve_save_path(NULL, rom, got, sizeof got)) return 1;
    FILE *f = fopen(def_save, "rb");
    expect("copied from psii.sram", f && fread(read_back, 1, sizeof read_back, f) == sizeof read_back &&
                                    !memcmp(read_back, old_bytes, sizeof old_bytes), 1);
    if (f) fclose(f);
    expect("old save kept", psii_save_file_ok(old_save), 1);
    snprintf(side, sizeof side, "%s.times", def_save);
    expect("dates copied", access(side, F_OK) == 0, 1);

    /* the new file exists: psii.sram is not copied over it again */
    memset(old_bytes, 0x44, sizeof old_bytes);
    if (!write_file(old_save, old_bytes, sizeof old_bytes)) return 1;
    if (!psii_resolve_save_path(NULL, rom, got, sizeof got)) return 1;
    f = fopen(def_save, "rb");
    expect("not overwritten", f && fgetc(f) == 0x33, 1);
    if (f) fclose(f);

    /* the same in a chosen folder */
    char custom_old[512];
    snprintf(custom_old, sizeof custom_old, "%s/psii.sram", custom_tmpl);
    if (!write_file(custom_old, old_bytes, sizeof old_bytes)) return 1;
    if (!psii_resolve_save_path_in(NULL, rom, custom_tmpl, got, sizeof got)) return 1;
    expect("chosen folder copy", psii_save_file_ok(custom_save), 1);
    expect("chosen folder old kept", psii_save_file_ok(custom_old), 1);

    if (fails) return 1;
    fprintf(stderr, "window config ok\n");
    return 0;
}
