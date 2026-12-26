/* clim_map_test rom-rt.bin [level]: reads every dungeon floor from the built ROM, checks that stairs
 * pair up and that every chest's number is in the game's table and its item has a name. With a level id (hex), prints that dungeon as text. No window and no running game. */
#include "mapdata.h"
#include "places.h"

#include <stdio.h>
#include <stdlib.h>

static ClimDungeon d;

int main(int argc, char **argv) {
    if (argc < 2) return fprintf(stderr, "usage: clim_map_test rom-rt.bin [level]\n"), 2;
    static uint8_t rom[1 << 20];
    FILE *f = fopen(argv[1], "rb");
    if (!f) return fprintf(stderr, "cannot read %s\n", argv[1]), 2;
    size_t n = fread(rom, 1, sizeof rom, f);
    fclose(f);
    int bad = 0, seen[256] = {0};
    for (unsigned level = 0; level < 0x80; level++) {
        if (!clim_map_is_dungeon(level) || seen[level]) continue;
        if (argc > 2 && level != (unsigned)strtoul(argv[2], NULL, 16)) continue;
        if (!clim_map_load(&d, rom, n, level)) {
            printf("FAIL: $%02X %s not read\n", level, clim_place_name(level));
            bad++;
            continue;
        }
        int count[CLIM_MARK_KINDS] = {0}, ends[256] = {0};
        for (int i = 0; i < d.floors; i++) {
            const ClimFloor *fl = &d.floor[i];
            int chests = 0;
            for (int k = 0; k < fl->marks; k++) {
                const ClimMark *m = &fl->mark[k];
                if (m->kind != CLIM_MARK_CHEST) continue;
                chests++;
                if (argc > 2) printf("  $%02X chest at %d,%d:%s", fl->level, m->x0, m->y0,
                                     m->treasures ? "" : " no treasure");
                for (int t = 0; t < m->treasures; t++) {
                    unsigned v = m->holds[t];
                    if (!m->number[t] || m->number[t] > clim_map_chest_count) {
                        printf("FAIL: $%02X chest number %u\n", fl->level, m->number[t]);
                        bad++;
                    }
                    if (v & CLIM_CHEST_ITEM && !clim_map_item_name(rom, n, v & 0xFF)) {
                        printf("FAIL: $%02X chest %u: item $%02X has no name\n", fl->level, m->number[t], v & 0xFF);
                        bad++;
                    }
                    if (argc > 2) printf(" [%u] $%04X", m->number[t], v);
                }
                if (argc > 2) printf("\n");
            }
            if (chests > 9) {                   /* the map numbers them with one digit */
                printf("FAIL: $%02X has %d chests\n", fl->level, chests);
                bad++;
            }
        }
        for (int i = 0; i < d.floors; i++) {
            const ClimFloor *fl = &d.floor[i];
            seen[fl->level] = 1;
            for (int k = 0; k < fl->marks; k++) {
                count[fl->mark[k].kind]++;
                ends[fl->mark[k].pair]++;
            }
            if (argc > 2) {
                printf("\n$%02X %s, %d x %d\n", fl->level, clim_place_name(fl->level), fl->w, fl->h);
                for (int k = 0; k < fl->marks; k++) {
                    const ClimMark *m = &fl->mark[k];
                    char label[3] = "-";
                    if (m->pair) clim_map_label(m->pair, label);
                    printf("  kind %d %s at %d,%d-%d,%d to $%02X %d,%d\n", m->kind, label,
                           m->x0, m->y0, m->x1, m->y1, m->to_level & 255, m->to_x, m->to_y);
                }
            }
        }
        int lone = 0;
        for (int i = 1; i < 256; i++) lone += ends[i] == 1;
        printf("%-27s floors %2d  stairs %3d (one end only %d)  exits %d  pits %d  chests %d  doors %d  story %d  "
               "examine %d\n", clim_place_name(level), d.floors, count[CLIM_MARK_STAIRS], lone,
               count[CLIM_MARK_EXIT], count[CLIM_MARK_PIT], count[CLIM_MARK_CHEST], count[CLIM_MARK_DOOR],
               count[CLIM_MARK_STORY], count[CLIM_MARK_EXAMINE]);
        clim_map_free(&d);
    }
    return bad != 0;
}
