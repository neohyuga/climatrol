/* Where there are clouds, what the pattern looks like, and how it is lit. No window and no ROM. */
#include "clouds.h"

#include <stdio.h>
#include <stdlib.h>

static int fails;

static void expect(const char *name, long got, long want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got %ld want %ld\n", name, got, want);
    fails++;
}

int main(void) {
    expect("Motavia", clim_clouds_place(0), 1);
    expect("Paseo", clim_clouds_place(4), 1);
    expect("Piata", clim_clouds_place(9), 1);
    expect("Dezolis", clim_clouds_place(3), 0);
    expect("Aukba is on Dezolis", clim_clouds_place(0xA), 0);
    expect("Shure", clim_clouds_place(0x17), 0);

    const int n = CLIM_CLOUD_SIZE;
    uint8_t *a = malloc((size_t)n * (size_t)n);
    if (!a) return 1;
    clim_clouds_make(a);
    long covered = 0, seam = 0, inside = 0;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            covered += a[y * n + x] != 0;
            if (x == 0) seam += abs(a[y * n] - a[y * n + n - 1]);
            if (x) inside += abs(a[y * n + x] - a[y * n + x - 1]);
        }
    long percent = covered * 100 / ((long)n * n);
    expect("some sky, mostly clear", percent >= 15 && percent <= 45, 1);
    expect("no seam where it repeats", seam <= inside / (n - 1) * 2, 1);   /* the edge is like any other column */
    free(a);

    expect("clear leaves the pixel", clim_clouds_blend(0xFF102030u, 0, 0xFFFFFF), 0xFF102030u);
    expect("half way", clim_clouds_blend(0xFF000000u, 128, 0x808080), 0xFF404040u);
    uint16_t cram[64] = {0};
    expect("black palette, black clouds", clim_clouds_lit(cram), 0);
    cram[5] = 0x0EEE;
    expect("full palette", clim_clouds_lit(cram), 0xE8EEFF);
    cram[5] = 0x0E00;
    expect("only blue left in a fade", clim_clouds_lit(cram), 0x0000FF);
    expect("solid in full light", clim_clouds_strength(0xE8EEFF), 256);
    expect("thin when only blue is left", clim_clouds_strength(0x0000FF), 85);
    expect("gone on black", clim_clouds_strength(0), 0);
    if (fails) return 1;
    fprintf(stderr, "clouds ok (%ld%% covered)\n", percent);
    return 0;
}
