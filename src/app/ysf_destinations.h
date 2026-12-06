#ifndef DM32_YSF_DESTINATIONS_H
#define DM32_YSF_DESTINATIONS_H

#include <stdint.h>

void ysf_destinations_open(uint8_t current, void (*set)(uint8_t));
void ysf_reply_to_last(uint32_t frequency, void (*set)(uint8_t));

#endif
