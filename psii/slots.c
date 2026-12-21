/* Dates for the four save slots. The cartridge stores no clock, and the
 * game's own slot window has no room for one, so the time lives in
 * <save>.times beside the save. A missing record stays "unknown". The file's
 * modification time is never used. */
#include "slots.h"
#include "userdir.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define SLOT_BYTES 1024
#define N_SLOTS 8
#define SUM_BYTES 926
#define NAME_AT 864
#define LEVEL_AT 0x0A
#define COUNT_AT 768
#define ID_AT 776
#define PLANET_AT 858

static const char k_copy[] =
    "SEGA MEGA DRIVE (C)SEGA 1988.NOVPHANTASY STAR 2       BACKUP RAMPROGRAMMED BY          NAKA YUJI";
_Static_assert(sizeof k_copy - 1 == 96, "slot copyright is 96 bytes");

/* Second tile of VDPCharacterMaps, then the English font. 0 is not a letter.
 * Printable ASCII is kept when the map has no letter, so a default "ROLF"
 * still reads. */
static const unsigned char k_letter[256] = {
    32,0,0,0,0,0,0,0,0,0,0,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,
    86,87,88,89,90,97,98,99,100,101,102,103,104,105,106,107,108,109,110,111,112,113,114,115,
    116,117,118,119,120,121,122,44,46,59,34,63,33,69,45,71,47,32,32,32,32,32,32,32,32,32,32,32,
    32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
    32,32,32,32,32,32,32,32,58,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
    32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
    32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
    32,32,32,32,32,32,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0
};

static char bound_path[4096];
static uint8_t shadow[N_SLOTS][SLOT_BYTES];
static int have_shadow;
static int64_t times_of[N_SLOTS];
static int logged;

static void log_once(const char *path) {
    if (logged) return;
    logged = 1;
    fprintf(stderr, "save times: could not update %s\n", path ? path : "(none)");
}

static int slot_real(const uint8_t *s) {
    unsigned sum = 0;
    for (int i = 0; i < SUM_BYTES; i++) sum += s[i];
    unsigned got = (unsigned)s[926] << 8 | s[927];
    if ((sum & 0xFFFF) != got) return 0;
    return memcmp(s + 928, k_copy, 96) == 0;
}

static int word_at(const uint8_t *s, int off) {
    if (off < 0 || off + 1 >= SLOT_BYTES) return 0;
    return (s[off] << 8) | s[off + 1];
}

int psii_glyph_char(unsigned g) { return k_letter[g & 255]; }

static void letter_name(const uint8_t *raw, char *dst, size_t n) {
    size_t k = 0;
    for (int i = 0; i < 4 && k + 1 < n; i++) {
        unsigned char c = raw[i];
        if (c == 0 || c == 0xC4) break;
        int ch = psii_glyph_char(c);
        if (ch <= 32) break;
        dst[k++] = (char)ch;
    }
    dst[k] = 0;
}

static void describe_one(const uint8_t *s, PsiiSlotView *v) {
    memset(v, 0, sizeof *v);
    snprintf(v->when, sizeof v->when, "unknown");
    if (!slot_real(s)) {
        snprintf(v->title, sizeof v->title, "empty");
        return;
    }
    v->present = 1;
    int count = word_at(s, COUNT_AT);
    if (count < 1 || count > 8) count = 1;
    char names[64];
    names[0] = 0;
    for (int i = 0; i < count; i++) {
        int id = word_at(s, ID_AT + i * 2);
        if (id < 0 || id > 7) id = 0;
        char one[8];
        letter_name(s + NAME_AT + id * 4, one, sizeof one);
        if (!one[0]) continue;
        if (names[0] && strlen(names) + strlen(one) + 3 < sizeof names)
            snprintf(names + strlen(names), sizeof names - strlen(names), ", %s", one);
        else if (!names[0])
            snprintf(names, sizeof names, "%s", one);
    }
    int lead = word_at(s, ID_AT);
    if (lead < 0 || lead > 7) lead = 0;
    int level = word_at(s, lead * 0x40 + LEVEL_AT);
    int planet = word_at(s, PLANET_AT);
    const char *place = planet == 0 ? "Motavia" : planet == 1 ? "Dezolis" : "Algo";
    if (!names[0]) snprintf(names, sizeof names, "Party");
    if (level < 0 || level > 99) level = 0;
    snprintf(v->title, sizeof v->title, "%s  Lv %d  %s", names, level, place);
}

static void sidecar_path(const char *sram, char *out, size_t n) {
    snprintf(out, n, "%s.times", sram);
}

static void load_times(const char *sram) {
    for (int i = 0; i < N_SLOTS; i++) times_of[i] = 0;
    char path[4200];
    sidecar_path(sram, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    char line[128];
    if (!fgets(line, sizeof line, f) || strncmp(line, "PSII1", 5)) {
        fclose(f);
        return;
    }
    while (fgets(line, sizeof line, f)) {
        int slot = -1;
        long long t = 0;
        if (sscanf(line, "%d %lld", &slot, &t) == 2 && slot >= 0 && slot < N_SLOTS && t > 0)
            times_of[slot] = (int64_t)t;
    }
    fclose(f);
}

static void format_time(int64_t t, char *dst, size_t n) {
    if (t <= 0) {
        snprintf(dst, n, "unknown");
        return;
    }
    time_t sec = (time_t)t;
    struct tm tm;
    if (!localtime_r(&sec, &tm)) {
        snprintf(dst, n, "unknown");
        return;
    }
    if (strftime(dst, n, "%Y-%m-%d %H:%M", &tm) == 0) snprintf(dst, n, "unknown");
}

static int write_times(const char *sram) {
    char path[4200];
    char body[512];
    sidecar_path(sram, path, sizeof path);
    int used = snprintf(body, sizeof body, "PSII1\n");
    if (used < 0) return 0;
    for (int i = 0; i < N_SLOTS && used < (int)sizeof body; i++) {
        int w = snprintf(body + used, sizeof body - (size_t)used, "%d %lld\n", i, (long long)times_of[i]);
        if (w < 0 || used + w >= (int)sizeof body) return 0;
        used += w;
    }
    if (!psii_write_atomic(path, body, (size_t)used)) {
        log_once(path);
        return 0;
    }
    return 1;
}

static void snapshot(const uint8_t *sram) {
    for (int i = 0; i < N_SLOTS; i++)
        memcpy(shadow[i], sram + i * SLOT_BYTES, SLOT_BYTES);
    have_shadow = 1;
}

void psii_slots_bind(const char *sram_path, const uint8_t *sram) {
    bound_path[0] = 0;
    have_shadow = 0;
    logged = 0;
    for (int i = 0; i < N_SLOTS; i++) times_of[i] = 0;
    if (!sram_path || !sram_path[0] || !sram) return;
    if (strlen(sram_path) + 8 >= sizeof bound_path) {
        log_once(sram_path);
        return;
    }
    snprintf(bound_path, sizeof bound_path, "%s", sram_path);
    load_times(bound_path);
    snapshot(sram);
}

void psii_slots_after_frame(int dirty, const uint8_t *sram) {
    if (!dirty || !sram || !bound_path[0]) return;
    if (!have_shadow) snapshot(sram);
    int changed = 0;
    time_t now = time(NULL);
    for (int i = 0; i < N_SLOTS; i++) {
        uint8_t *slot = (uint8_t *)sram + i * SLOT_BYTES;
        if (memcmp(shadow[i], slot, SLOT_BYTES) == 0) continue;
        memcpy(shadow[i], slot, SLOT_BYTES);
        if (now > 0) {
            /* Slots 4-7 are the backups of 0-3, written in the same save.
             * A change to either copy dates the slot the list shows. */
            int shown = i < 4 ? i : i - 4;
            times_of[shown] = (int64_t)now;
            if (shown != i) times_of[i] = (int64_t)now;
            changed = 1;
        }
    }
    if (changed) write_times(bound_path);
}

static int import_save(const uint8_t *data, size_t n, uint8_t *out) {
    if (n == 8192) {
        memcpy(out, data, 8192);
        return 1;
    }
    if (n == 16384) {
        for (int i = 0; i < 8192; i++) out[i] = data[2 * i + 1];
        return 1;
    }
    return 0;
}

int psii_slots_describe(const char *sram_path, PsiiSlotView out[4]) {
    for (int i = 0; i < 4; i++) {
        memset(&out[i], 0, sizeof out[i]);
        snprintf(out[i].title, sizeof out[i].title, "empty");
        snprintf(out[i].when, sizeof out[i].when, "unknown");
    }
    if (!sram_path || !sram_path[0]) return 0;
    FILE *f = fopen(sram_path, "rb");
    if (!f) return 0;
    uint8_t raw[16384];
    size_t n = fread(raw, 1, sizeof raw, f);
    int extra = fgetc(f);
    fclose(f);
    if (extra != EOF) return 0;
    uint8_t sram[8192];
    if (!import_save(raw, n, sram)) return 0;
    int64_t saved[N_SLOTS];
    for (int i = 0; i < N_SLOTS; i++) saved[i] = 0;
    char side[4200];
    sidecar_path(sram_path, side, sizeof side);
    FILE *sf = fopen(side, "rb");
    if (sf) {
        char line[128];
        if (fgets(line, sizeof line, sf) && !strncmp(line, "PSII1", 5)) {
            while (fgets(line, sizeof line, sf)) {
                int slot = -1;
                long long t = 0;
                if (sscanf(line, "%d %lld", &slot, &t) == 2 && slot >= 0 && slot < N_SLOTS && t > 0)
                    saved[slot] = (int64_t)t;
            }
        }
        fclose(sf);
    }
    int64_t best = 0;
    int best_i = -1;
    for (int i = 0; i < 4; i++) {
        describe_one(sram + i * SLOT_BYTES, &out[i]);
        if (!out[i].present) continue;
        if (saved[i] > 0) {
            out[i].dated = 1;
            format_time(saved[i], out[i].when, sizeof out[i].when);
            if (saved[i] >= best) {
                best = saved[i];
                best_i = i;
            }
        }
    }
    if (best_i >= 0) out[best_i].newest = 1;
    return 1;
}

void psii_slots_cards(const uint8_t *sram, PsiiSlotCard out[4]) {
    int64_t best = 0;
    int best_i = -1;
    for (int i = 0; i < 4; i++) {
        PsiiSlotCard *c = &out[i];
        memset(c, 0, sizeof *c);
        c->lead = -1;
        snprintf(c->when, sizeof c->when, "unknown");
        if (!sram) continue;
        const uint8_t *s = sram + i * SLOT_BYTES;
        if (!slot_real(s)) continue;
        c->present = 1;
        {
            int lead = word_at(s, ID_AT);
            c->lead = lead >= 0 && lead <= 7 ? lead : 0;
        }
        int count = word_at(s, COUNT_AT);
        if (count < 1) count = 1;
        if (count > 5) count = 5;
        for (int m = 0; m < count; m++) {
            int id = word_at(s, ID_AT + m * 2);
            if (id < 0 || id > 7) id = 0;
            letter_name(s + NAME_AT + id * 4, c->names[c->members], sizeof c->names[0]);
            if (!c->names[c->members][0]) continue;
            int lv = word_at(s, id * 0x40 + LEVEL_AT);
            c->levels[c->members] = lv < 0 || lv > 99 ? 0 : lv;
            c->members++;
        }
        int planet = word_at(s, PLANET_AT);
        c->planet = planet == 0 || planet == 1 ? planet : 2;
        if (times_of[i] > 0) {
            c->dated = 1;
            format_time(times_of[i], c->when, sizeof c->when);
            if (times_of[i] >= best) {
                best = times_of[i];
                best_i = i;
            }
        }
    }
    if (best_i >= 0) out[best_i].newest = 1;
}
