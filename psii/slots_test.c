/* Slot dates from a buffer. Does not open the owner's save. */
#include "slots.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static int fails;

static void expect(const char *name, int got, int want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got %d want %d\n", name, got, want);
    fails++;
}

static const char k_copy[] =
    "SEGA MEGA DRIVE (C)SEGA 1988.NOVPHANTASY STAR 2       BACKUP RAMPROGRAMMED BY          NAKA YUJI";

static void finish_slot(uint8_t *slot) {
    memcpy(slot + 928, k_copy, 96);
    unsigned sum = 0;
    for (int i = 0; i < 926; i++) sum += slot[i];
    slot[926] = (uint8_t)((sum >> 8) & 0xFF);
    slot[927] = (uint8_t)(sum & 0xFF);
}

static void fill_omar(uint8_t *slot, int level) {
    memset(slot, 0, 1024);
    slot[768] = 0x00;
    slot[769] = 0x01;
    slot[776] = 0x00;
    slot[777] = 0x00;
    slot[0x0A] = 0x00;
    slot[0x0B] = (uint8_t)level;
    slot[864] = 0x19;
    slot[865] = 0x17;
    slot[866] = 0x0B;
    slot[867] = 0x1C;
    finish_slot(slot);
}

int main(void) {
    char dir[] = "/tmp/psii-slots-XXXXXX";
    if (!mkdtemp(dir)) return 1;
    char path[256];
    snprintf(path, sizeof path, "%s/psii.sram", dir);
    uint8_t sram[8192];
    memset(sram, 0, sizeof sram);
    fill_omar(sram, 12);

    FILE *f = fopen(path, "wb");
    if (!f || fwrite(sram, 1, sizeof sram, f) != sizeof sram) return 1;
    fclose(f);
    struct timespec old[2];
    old[0].tv_sec = 1000000000;
    old[0].tv_nsec = 0;
    old[1] = old[0];
    if (utimensat(AT_FDCWD, path, old, 0) != 0) return 1;

    PsiiSlotView v[4];
    expect("describe", psii_slots_describe(path, v), 1);
    expect("present", v[0].present, 1);
    expect("not dated", v[0].dated, 0);
    expect("not newest", v[0].newest, 0);
    expect("when unknown", strcmp(v[0].when, "unknown") == 0, 1);
    if (!strstr(v[0].title, "ROLF") || !strstr(v[0].title, "Lv 12") || !strstr(v[0].title, "Motavia")) {
        fprintf(stderr, "FAIL title %s\n", v[0].title);
        fails++;
    }
    expect("slot 2 empty", v[1].present, 0);
    if (strstr(v[0].when, "2001")) {
        fprintf(stderr, "FAIL used mtime %s\n", v[0].when);
        fails++;
    }

    char side[300];
    snprintf(side, sizeof side, "%s.times", path);
    psii_slots_bind(path, sram);
    sram[10] ^= 0xFF;
    finish_slot(sram);
    psii_slots_after_frame(0, sram);
    if (access(side, F_OK) == 0) {
        fprintf(stderr, "FAIL dirty 0 wrote a sidecar\n");
        fails++;
    }
    psii_slots_bind(path, sram);
    psii_slots_after_frame(1, sram);
    if (access(side, F_OK) == 0) {
        fprintf(stderr, "FAIL unchanged bytes wrote a sidecar\n");
        fails++;
    }
    sram[20] ^= 0x5A;
    finish_slot(sram);
    psii_slots_after_frame(1, sram);
    expect("dated now", psii_slots_describe(path, v), 1);
    expect("dated", v[0].dated, 1);
    expect("newest", v[0].newest, 1);
    if (strcmp(v[0].when, "unknown") == 0 || strstr(v[0].when, "2001")) {
        fprintf(stderr, "FAIL date %s\n", v[0].when);
        fails++;
    }

    char body[256];
    FILE *sf = fopen(side, "rb");
    size_t got = sf ? fread(body, 1, sizeof body - 1, sf) : 0;
    if (sf) fclose(sf);
    body[got] = 0;
    char snap[256];
    memcpy(snap, body, got + 1);
    sram[1024] ^= 0x11;
    psii_slots_after_frame(0, sram);
    sf = fopen(side, "rb");
    got = sf ? fread(body, 1, sizeof body - 1, sf) : 0;
    if (sf) fclose(sf);
    body[got] = 0;
    if (strcmp(body, snap) != 0) {
        fprintf(stderr, "FAIL dirty 0 changed the sidecar\n");
        fails++;
    }

    uint8_t copy[8192];
    memcpy(copy, sram, sizeof copy);
    copy[4 * 1024] ^= 0x22;
    psii_slots_bind(path, sram);
    psii_slots_after_frame(1, copy);
    expect("backup dates slot", psii_slots_describe(path, v), 1);
    expect("backup dated", v[0].dated, 1);

    psii_slots_bind(NULL, sram);
    char stray[256];
    snprintf(stray, sizeof stray, "%s/nope.sram.times", dir);
    psii_slots_after_frame(1, sram);
    if (access(stray, F_OK) == 0) {
        fprintf(stderr, "FAIL null path wrote a sidecar\n");
        fails++;
    }
    expect("missing", psii_slots_describe("/tmp/psii-no-such-save.sram", v), 0);

    remove(side);
    remove(path);
    rmdir(dir);
    if (fails) return 1;
    fprintf(stderr, "slots ok\n");
    return 0;
}
