#include "padmap.h"
#include "bus.h"

void clim_pad_swap(ClimPad *pad) {
    int south = pad->south, west = pad->west;
    pad->south = pad->east;
    pad->east = south;
    pad->west = pad->north;
    pad->north = west;
}

uint8_t clim_map_pad(const ClimPad *pad) {
    uint8_t p = 0;
    if (!pad) return 0;
    if (pad->up || pad->axis_y < -CLIM_PAD_DEADZONE) p |= PAD_UP;
    if (pad->down || pad->axis_y > CLIM_PAD_DEADZONE) p |= PAD_DOWN;
    if (pad->left || pad->axis_x < -CLIM_PAD_DEADZONE) p |= PAD_LEFT;
    if (pad->right || pad->axis_x > CLIM_PAD_DEADZONE) p |= PAD_RIGHT;
    if (pad->west) p |= PAD_A;
    if (pad->south) p |= PAD_B;
    if (pad->east) p |= PAD_C;
    if (pad->start) p |= PAD_START;
    return p;
}
