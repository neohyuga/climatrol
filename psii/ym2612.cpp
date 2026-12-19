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
}
