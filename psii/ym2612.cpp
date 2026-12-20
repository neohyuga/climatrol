// The YM2612 through ymfm (BSD-3, third_party/ymfm). Native rate: clock / 144 = 53267 Hz.
#include "ymfm_opn.h"
#include <cstdint>

namespace {
class Iface : public ymfm::ymfm_interface {};
Iface iface;
ymfm::ym2612 chip(iface);
}

extern "C" {
void ym_reset(void) { chip.reset(); }
void ym_write(unsigned port, uint8_t v) { chip.write(port & 3, v); }
uint8_t ym_read(void) { return chip.read_status(); }
void ym_generate(int32_t *left, int32_t *right, int n) {
    ymfm::ym2612::output_data o;
    for (int i = 0; i < n; i++) {
        chip.generate(&o);
        left[i] = o.data[0];
        right[i] = o.data[1];
    }
}
void ym_quiet_channel(int ch) {
    if (ch < 0 || ch > 5) return;
    static const unsigned key[6] = {0, 1, 2, 4, 5, 6};
    unsigned addr = ch < 3 ? 0u : 2u;
    unsigned data = ch < 3 ? 1u : 3u;
    unsigned slot = (unsigned)(ch % 3);
    static const uint8_t tl[4] = {0x40, 0x44, 0x48, 0x4C};
    for (int op = 0; op < 4; op++) {
        ym_write(addr, (uint8_t)(tl[op] + slot));
        ym_write(data, 0x7F);
    }
    ym_write(0, 0x28);
    ym_write(1, (uint8_t)key[ch]);
}
}
