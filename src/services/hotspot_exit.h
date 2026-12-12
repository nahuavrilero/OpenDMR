#ifndef DM32_HOTSPOT_EXIT_H
#define DM32_HOTSPOT_EXIT_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// MMVDM's explicit shutdown frame; ordinary QSO information must never exit the hotspot.
static inline bool hotspot_exit_frame(const uint8_t *frame, uint8_t length)
{
    static const uint8_t command[] = {0xE0, 8, 0x91, 252, 'O', 'D', 'M', 'R'};
    return length == sizeof(command) && memcmp(frame, command, sizeof(command)) == 0;
}

#endif
