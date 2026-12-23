/* Start the game, leave after 30 frames, and do that ten times.
 * The save you pass is copied first. This program does not write that path.
 *
 *   clim_cycle_test rom.bin save.sram
 */
#include "frame.h"
#include "m68k.h"
#include "run.h"
#include "sound.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static jmp_buf back;
static int armed;

static int copy_file(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return 0;
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return 0; }
    char buf[65536];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, n, out) != n) ok = 0;
    if (ferror(in)) ok = 0;
    if (fclose(out) != 0) ok = 0;
    fclose(in);
    return ok;
}

void platform_audio(const int16_t *s, int n) { (void)s; (void)n; }

void platform_fatal(const char *report) {
    fprintf(stderr, "FATAL: %s\n", report);
    exit(1);
}

void platform_frame(const uint32_t *px, int w, int h) {
    (void)px;
    (void)w;
    (void)h;
    if (!armed || frame_count < 30) return;
    if (m68k_ram[0xF600] == 0xAB) {
        fprintf(stderr, "FAIL: screen byte was already AB\n");
        exit(1);
    }
    m68k_ram[0xF600] = 0xAB;
    longjmp(back, 1);
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: clim_cycle_test rom.bin save.sram\n");
        return 2;
    }
    char tmp[] = "/tmp/climatrol-cycle-XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) {
        fprintf(stderr, "FAIL: mkstemp\n");
        return 1;
    }
    close(fd);
    if (!copy_file(argv[2], tmp)) {
        fprintf(stderr, "FAIL: could not copy %s\n", argv[2]);
        unlink(tmp);
        return 1;
    }
    for (int i = 0; i < 10; i++) {
        if (!clim_load(argv[1], tmp)) {
            fprintf(stderr, "FAIL: load %d\n", i + 1);
            unlink(tmp);
            return 1;
        }
        armed = 1;
        if (setjmp(back) == 0) clim_run();
        armed = 0;
        if (m68k_ram[0xF600] != 0xAB) {
            fprintf(stderr, "FAIL: trip %d screen %02x\n", i + 1, m68k_ram[0xF600]);
            unlink(tmp);
            return 1;
        }
        clim_unload();
        fprintf(stderr, "cycle %d\n", i + 1);
    }
    if (!clim_load(argv[1], tmp)) {
        fprintf(stderr, "FAIL: reload\n");
        unlink(tmp);
        return 1;
    }
    if (m68k_ram[0xF600] != 0) {
        fprintf(stderr, "FAIL: relaunch screen %02x\n", m68k_ram[0xF600]);
        clim_unload();
        unlink(tmp);
        return 1;
    }
    clim_unload();
    unlink(tmp);
    printf("cycle ok\n");
    return 0;
}
