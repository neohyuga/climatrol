/* Play statistics: what each save event keeps, the loss that survives a load, the clock and the file. */
#include "stats.h"

#include <stdio.h>
#include <stdlib.h>

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static void event(int e) { clim_stats_write(CLIM_STATS_EVENT, (uint16_t)e); }

int main(void) {
    const char *save = "stats_test.sram", *file = "stats_test.sram.stats";
    remove(file);
    clim_stats_bind(save);
    clim_stats_new();
    clim_stats_tick(1000);
    clim_stats_tick(1016);
    clim_stats_tick(9000);                       /* a sleep: not played */
    clim_stats_tick(9020);
    clim_stats_break();
    clim_stats_tick(9100);                       /* after a break: not played */
    CHECK(clim_stats_now()->ms == 36);
    event(CLIM_STATS_ENTERED);
    event(CLIM_STATS_WON);
    clim_stats_write(CLIM_STATS_STEP, 1);
    clim_stats_write(CLIM_STATS_MST_HI, 1);
    clim_stats_write(CLIM_STATS_MST_LO, 2);
    CHECK(clim_stats_now()->mst == 65538);
    clim_stats_save(1);

    event(CLIM_STATS_ENTERED);                   /* after the save, then a game over */
    clim_stats_write(CLIM_STATS_STEP, 1);
    event(CLIM_STATS_LOST);
    clim_stats_load(1);
    CHECK(clim_stats_now()->entered == 1 && clim_stats_now()->steps == 1);
    CHECK(clim_stats_now()->lost == 1);

    clim_stats_bind(save);                       /* from the file */
    CHECK(clim_stats_slot(1)->ms == 36 && clim_stats_slot(1)->won == 1 && clim_stats_slot(1)->lost == 1);
    CHECK(clim_stats_slot(1)->mst == 65538);
    CHECK(clim_stats_slot(0)->entered == 0);
    clim_stats_load(1);
    clim_stats_save(2);                          /* a copy takes the loss with it */
    CHECK(clim_stats_slot(2)->lost == 1);

    clim_stats_new();                            /* lost before the first save: kept once saved */
    event(CLIM_STATS_LOST);
    CHECK(clim_stats_slot(2)->lost == 1);
    clim_stats_save(3);
    CHECK(clim_stats_slot(3)->lost == 1 && clim_stats_slot(3)->entered == 0);
    clim_stats_erase(3);
    CHECK(clim_stats_slot(3)->lost == 0);
    event(CLIM_STATS_LOST);                      /* the erased slot is not written to */
    CHECK(clim_stats_slot(3)->lost == 0);

    remove(file);
    puts(failed ? "stats: FAILED" : "stats: ok");
    return failed;
}
