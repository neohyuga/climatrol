/* Debug build (-DCLIM_TRACE): every recompiled block calls m68k_trace(pc).
 *   CLIM_TRACE_PC=11364,1136E   print registers each time one of these blocks runs
 *   CLIM_TRACE_FROM=N           ...only from frame N on
 * Output goes to stderr. */
#include "m68k.h"
#include "frame.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t m68k_trace_pc;
static uint32_t watch[64];
static int nwatch = -1;
static unsigned long long from;

void m68k_trace(uint32_t pc) {
    m68k_trace_pc = pc;
    if (nwatch < 0) {
        nwatch = 0;
        const char *e = getenv("CLIM_TRACE_PC");
        for (; e && *e && nwatch < 64; ) { watch[nwatch++] = (uint32_t)strtoul(e, (char **)&e, 16); if (*e == ',') e++; }
        if (getenv("CLIM_TRACE_FROM")) from = strtoull(getenv("CLIM_TRACE_FROM"), NULL, 10);
    }
    if (frame_count < from) return;
    for (int i = 0; i < nwatch; i++)
        if (watch[i] == pc) {
            fprintf(stderr, "f%llu %06X d:", (unsigned long long)frame_count, pc);
            for (int k = 0; k < 8; k++) fprintf(stderr, " %08X", m68k.d[k]);
            fprintf(stderr, " a:");
            for (int k = 0; k < 7; k++) fprintf(stderr, " %08X", m68k.a[k]);
            fprintf(stderr, " sp %08X\n", m68k.a[7]);
        }
}
