#ifndef DM32_APRS_RX_H
#define DM32_APRS_RX_H

#include <stdbool.h>
#include <stdint.h>

#define APRS_RX_HISTORY_SIZE 10
#define APRS_RX_INFO_SIZE 256
#define APRS_RX_TEXT_SIZE 268 // callsign and SSID, ": ", APRS information, NUL

void aprs_rx_format(char text[APRS_RX_TEXT_SIZE], const char *source, const uint8_t *payload, unsigned length);

// The radio task owns the audio capture. The decoded text is published by the AF task.
bool aprs_rx_start(uint16_t number, uint32_t frequency, uint8_t config);
void aprs_rx_stop(void);
bool aprs_rx_active(void);
bool aprs_rx_latest(uint16_t number, uint32_t frequency, uint8_t config, char text[APRS_RX_TEXT_SIZE],
                    uint32_t *received_ms);

typedef struct {
    uint32_t received_ms;
    char source[10];
} aprs_rx_summary_t;

int aprs_rx_count(void);
int aprs_rx_history(aprs_rx_summary_t out[APRS_RX_HISTORY_SIZE]); // newest first
bool aprs_rx_message(const char *source, char text[APRS_RX_TEXT_SIZE], uint32_t *received_ms);

#endif
