#include <assert.h>
#include <stdint.h>
#include "hotspot_exit.h"

int main(void)
{
    uint8_t frame[] = {0xE0, 8, 0x91, 252, 'O', 'D', 'M', 'R'};
    assert(hotspot_exit_frame(frame, sizeof(frame)));
    for (unsigned i = 0; i < sizeof(frame); ++i) {
        assert(!hotspot_exit_frame(frame, (uint8_t)i));
        frame[i] ^= 1;
        assert(!hotspot_exit_frame(frame, sizeof(frame)));
        frame[i] ^= 1;
    }
    return 0;
}
