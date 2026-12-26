/*
 * Mega Drive bus outside work RAM (and outside the inline ROM fast path).
 *
 *   $000000-$0BFFFF  ROM (768 KB); $200001-$203FFF odd bytes = battery SRAM,
 *                    always mapped (the game never writes $A130F1; the header
 *                    declares the window and the game uses all 8 KB of it)
 *   $A00000-$A01FFF  Z80 RAM          $A04000-$A04003  YM2612
 *   $A10001          version          $A10003/5        pad data
 *   $A11100          Z80 bus request  $A11200          Z80 reset
 *   $A15000-$A15015  bestiary counts (bestiary.h; words only, the port's own)
 *   $A15020          a word opens the dungeon map (map.h; the port's own)
 *   $A15022-$A1502B  play statistics (stats.h; words only, the port's own)
 *   $C00000-$C00003  VDP data         $C00004-$C00007  VDP control/status
 *   $C00008-$C0000F  HV counter       $C00011          PSG
 */
#include "bus.h"
#include "bestiary.h"
#include "map.h"
#include "stats.h"
#include "statscreen.h"
#include "musicscreen.h"
#include "m68k.h"
#include "sound.h"
#include "vdp.h"

#include <string.h>

uint8_t m68k_ram[0x10000];
const uint8_t *m68k_rom;
uint32_t m68k_rom_size;
uint32_t m68k_rom_fast;

/* ------------------------------------------------------------------ SRAM */
uint8_t bus_sram[BUS_SRAM_SIZE];
int bus_sram_dirty;

static int sram_index(uint32_t a) {
    if (a < 0x200000 || a > 0x203FFF || !(a & 1)) return -1;
    return (int)((a - 0x200001) >> 1);
}

int bus_sram_import(const uint8_t *data, size_t n) {
    if (n == BUS_SRAM_SIZE) { memcpy(bus_sram, data, n); return 1; }
    if (n == 2 * BUS_SRAM_SIZE) {
        for (size_t i = 0; i < BUS_SRAM_SIZE; i++) bus_sram[i] = data[2 * i + 1];
        return 1;
    }
    return 0;
}

size_t bus_sram_export(uint8_t *out) {
    memcpy(out, bus_sram, BUS_SRAM_SIZE);
    return BUS_SRAM_SIZE;
}

/* ------------------------------------------------------------------ pads */
uint8_t bus_pad[2];
static uint8_t pad_th[2] = {0x40, 0x40};

static uint8_t pad_read(int n) {
    uint8_t b = bus_pad[n], v;
    if (pad_th[n]) {                       /* TH=1: C B R L D U */
        v = (uint8_t)((b & 0x0F) | (b >> 6 & 1) << 5 | (b >> 5 & 1) << 4);
        return (uint8_t)(0x40 | (~v & 0x3F));
    }
    v = (uint8_t)((b & 0x03) | (b >> 7 & 1) << 5 | (b >> 4 & 1) << 4);   /* TH=0: Start A 0 0 D U */
    return (uint8_t)(~v & 0x33);
}

void bus_init(const uint8_t *rom, uint32_t size) {
    m68k_rom = rom;
    m68k_rom_size = size;
    m68k_rom_fast = size;
    memset(m68k_ram, 0, sizeof m68k_ram);
    pad_th[0] = pad_th[1] = 0x40;
    sound_init();
    vdp_reset();
}

/* ------------------------------------------------------------------ reads */
uint8_t bus_rd8(uint32_t a) {
    a &= 0xFFFFFF;
    int si = sram_index(a);
    if (si >= 0) return bus_sram[si];
    if (a < m68k_rom_size) return m68k_rom[a];
    if (a >= 0xA00000 && a < 0xA10000) return sound_68k_read(a);
    switch (a) {
    case 0xA10001: return 0xA0;                         /* overseas, NTSC, no expansion */
    case 0xA10003: return pad_read(0);
    case 0xA10005: return pad_read(1);
    case 0xA11100: return (uint8_t)(sound_busreq_read() >> 8);
    case 0xA11101: return (uint8_t)sound_busreq_read();
    }
    if (a >= 0xC00000 && a < 0xC00020) {
        uint16_t w = bus_rd16(a & ~1u);
        return (uint8_t)(a & 1 ? w : w >> 8);
    }
    return 0;
}

uint16_t bus_rd16(uint32_t a) {
    a &= 0xFFFFFF;
    if (a >= 0xC00000 && a < 0xC00020) {
        switch (a & 0x1C) {
        case 0x00: return vdp_read_data();
        case 0x04: return vdp_read_status();
        case 0x08: case 0x0C: return vdp_read_hv();
        }
        return 0;
    }
    if (a >= CLIM_BESTIARY_BASE && a < CLIM_BESTIARY_END) return clim_bestiary_read(a);
    return (uint16_t)(bus_rd8(a) << 8 | bus_rd8(a + 1));
}

/* ------------------------------------------------------------------ writes */
void bus_wr8(uint32_t a, uint8_t v) {
    a &= 0xFFFFFF;
    int si = sram_index(a);
    if (si >= 0) {
        if (bus_sram[si] != v) bus_sram_dirty = 1;
        bus_sram[si] = v;
        return;
    }
    if (a >= 0xA00000 && a < 0xA10000) { sound_68k_write(a, v); return; }
    if (a >= 0xC00010 && a < 0xC00018) { if (a & 1) sound_psg_write(v); return; }
    if (a >= 0xC00000 && a < 0xC00010) {                /* byte writes reach the VDP doubled */
        bus_wr16(a & ~1u, (uint16_t)(v << 8 | v));
        return;
    }
    switch (a) {
    case 0xA11100: sound_busreq_write((uint16_t)(v << 8)); return;
    case 0xA11200: sound_reset_write((uint16_t)(v << 8)); return;
    case 0xA10003: pad_th[0] = v & 0x40; return;
    case 0xA10005: pad_th[1] = v & 0x40; return;
    }
}

void bus_wr16(uint32_t a, uint16_t v) {
    a &= 0xFFFFFF;
    if (a >= 0xC00000 && a < 0xC00010) {
        if ((a & 0x0C) == 0x00) vdp_write_data(v);
        else if ((a & 0x0C) == 0x04) vdp_write_control(v);
        return;
    }
    if (a >= CLIM_BESTIARY_BASE && a < CLIM_BESTIARY_END) {
        clim_bestiary_write(a, v);
        /* the statistics follow the same slots */
        switch (a - CLIM_BESTIARY_BASE) {
        case 0x4: clim_stats_save(v); break;
        case 0x6: clim_stats_load(v); break;
        case 0x8: clim_stats_erase(v); break;
        case 0xA: clim_stats_new(); break;
        }
        return;
    }
    if (a == CLIM_STATS_SCREEN) { clim_statscreen_open(); return; }
    if (a >= CLIM_STATS_BASE && a < CLIM_STATS_END) { clim_stats_write(a, v); return; }
    if (a == CLIM_MAP_PORT) { clim_map_open(); return; }
    if (a == CLIM_MUSIC_PORT) { clim_musicscreen_open(); return; }
    if (a == 0xA11100) { sound_busreq_write(v); return; }
    if (a == 0xA11200) { sound_reset_write(v); return; }
    if (a >= 0xC00010 && a < 0xC00018) { sound_psg_write((uint8_t)v); return; }
    if (a >= 0xA00000 && a < 0xA10000) { bus_wr8(a, (uint8_t)(v >> 8)); return; }   /* Z80 side sees the high byte */
    bus_wr8(a, (uint8_t)(v >> 8));
    bus_wr8(a + 1, (uint8_t)v);
}

void m68k_reset_insn(void) {}
