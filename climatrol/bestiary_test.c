/* Bestiary storage through its registers, on a temporary file. No ROM, no save. */
#include "bestiary.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

enum { MET = 0, KILL = 2, SAVE = 4, LOAD = 6, ERASE = 8, NEW = 0xA, SELECT = 0xC, NTH = 0xE, TOTAL = 0x10 };

static int fails;

static void expect(const char *name, int got, int want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got %d want %d\n", name, got, want);
    fails++;
}

static void put(int reg, int v) { clim_bestiary_write(CLIM_BESTIARY_BASE + (uint32_t)reg, (uint16_t)v); }
static int get(int reg) { return clim_bestiary_read(CLIM_BESTIARY_BASE + (uint32_t)reg); }
static int kills(int id) { put(SELECT, id); return get(SELECT); }
static int nth(int n) { put(NTH, n); return get(NTH); }

int main(void) {
    char dir[] = "/tmp/climatrol-bestiary-XXXXXX";
    if (!mkdtemp(dir)) return 1;
    char sram[256], side[300];
    snprintf(sram, sizeof sram, "%s/game.sram", dir);
    snprintf(side, sizeof side, "%s.kills", sram);

    clim_bestiary_bind(sram);                       /* an older save: no file */
    expect("old save met", get(TOTAL), 0);
    expect("no file yet", access(side, F_OK), -1);

    put(MET, 19);
    put(MET, 8);
    put(KILL, 19);
    put(KILL, 19);
    put(MET, 0);                                    /* not enemies */
    put(KILL, 130);
    expect("met", get(TOTAL), 2);
    expect("first met", nth(0), 8);
    expect("second met", nth(1), 19);
    expect("past the end", nth(2), 0);
    expect("kills", kills(19), 2);
    expect("met only", kills(8), 0);
    put(SAVE, 0);

    put(KILL, 1);
    put(SAVE, 1);
    put(LOAD, 0);
    expect("slot 0 without slot 1's", kills(1), 0);
    expect("slot 0 kills", kills(19), 2);
    put(LOAD, 1);
    expect("slot 1 kills", kills(1), 1);

    put(SAVE, 0);                                   /* overwrite */
    put(LOAD, 0);
    expect("overwritten", kills(1), 1);

    clim_bestiary_bind(sram);                       /* a later run */
    expect("nothing before Continue", get(TOTAL), 0);
    put(LOAD, 1);
    expect("read back", kills(19), 2);

    put(ERASE, 1);
    put(LOAD, 1);
    expect("erased", get(TOTAL), 0);
    put(LOAD, 0);
    expect("other slot kept", kills(19), 2);
    put(NEW, 0);
    expect("new game", get(TOTAL), 0);
    put(LOAD, 0);
    expect("new game keeps the slot", kills(19), 2);
    put(SAVE, 4);                                   /* there are four slots */
    put(LOAD, 7);
    expect("bad slot ignored", kills(19), 2);

    for (int i = 0; i < CLIM_BESTIARY_MAX + 5; i++) put(KILL, 129);
    expect("cap", kills(129), CLIM_BESTIARY_MAX);
    put(SAVE, 3);
    put(NEW, 0);
    put(LOAD, 3);
    expect("cap saved, two bytes", kills(129), CLIM_BESTIARY_MAX);

    FILE *f = fopen(side, "wb");                    /* a damaged file counts as none */
    if (f) { fputs("junk", f); fclose(f); }
    clim_bestiary_bind(sram);
    put(LOAD, 0);
    expect("damaged file", get(TOTAL), 0);

    unlink(side);
    rmdir(dir);
    if (!fails) puts("bestiary: all passed");
    return fails != 0;
}
