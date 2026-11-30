#ifndef DM32_APRS_DEMOD_H
#define DM32_APRS_DEMOD_H

#include <stdint.h>

// Bell 202 at 8 kHz. The source and payload belong to the callback for the duration of the call.
typedef void (*aprs_packet_fn)(const char *source, const uint8_t *payload, unsigned length);

void aprs_demod_reset(void); // the audio stream started or samples were lost
void aprs_demod_feed(const int16_t *samples, unsigned count, aprs_packet_fn packet);

extern volatile uint32_t aprs_demod_debug[2]; // flags, frames rejected by FCS (across timing candidates)

#endif
