/*
 * OpenDMR, AX.25 UI packets from the APRS channel's FM discriminator (8 kHz).
 * The shared audio receiver polls the HR_C7000. This receiver needs no vocoder overlay.
 */

#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "afrx.h"
#include "aprs_demod.h"
#include "aprs_rx.h"
#include "p25_phy.h"
#include "systime.h"
#include "ui.h"
#include "vocoder.h"

typedef struct {
    uint32_t frequency;
    uint16_t number;
    uint8_t config;
} channel_key_t;

static channel_key_t listening;
static struct {
    channel_key_t channel;
    uint32_t received_ms;
    uint16_t length;
    char source[10];
    uint8_t payload[APRS_RX_INFO_SIZE];
} aprs_rx_last_packet; // keep the bytes untouched for debugging
static uint32_t missed;

typedef struct {
    aprs_rx_summary_t summary;
    uint16_t length;
    uint8_t payload[APRS_RX_INFO_SIZE];
} history_packet_t;

static history_packet_t history[APRS_RX_HISTORY_SIZE];
static unsigned history_next;
static int history_count;
static uint32_t history_sequence;

static unsigned history_slot(unsigned offset)
{
    return (history_next + APRS_RX_HISTORY_SIZE - 1 - offset) % APRS_RX_HISTORY_SIZE;
}

// Read the counter words over the cable with dm32dbg.py and the addresses from this build's ELF.
enum { STARTS, START_FAILED, HALVES, MISSED, PEAK_US, AUDIO_SPAN, PACKETS };
volatile uint32_t aprs_rx_debug[7];

static void receive_packet(const char *source, const uint8_t *payload, unsigned length)
{
    size_t source_size = strlen(source) + 1;

    taskENTER_CRITICAL();
    aprs_rx_last_packet.channel = listening;
    aprs_rx_last_packet.received_ms = systime_get_ms();
    aprs_rx_last_packet.length = (uint16_t)length;
    memcpy(aprs_rx_last_packet.source, source, source_size);
    memcpy(aprs_rx_last_packet.payload, payload, length);
    history_packet_t *packet = &history[history_next];
    packet->summary.sequence = ++history_sequence;
    packet->summary.received_ms = aprs_rx_last_packet.received_ms;
    memcpy(packet->summary.source, source, source_size);
    packet->length = (uint16_t)length;
    memcpy(packet->payload, payload, length);
    history_next = (history_next + 1) % APRS_RX_HISTORY_SIZE;
    if (history_count < APRS_RX_HISTORY_SIZE) {
        history_count++;
    }
    taskEXIT_CRITICAL();
    aprs_rx_debug[PACKETS]++;

    const ui_event_t ev = {.type = UI_EVENT_DATA, .what = UI_DATA_SIGNAL};
    ui_post(&ev);
}

static void reset_decoder(void)
{
    missed = aprs_rx_debug[MISSED];
    aprs_demod_reset();
}

static void decode_samples(int16_t *samples, int count)
{
    if (missed != aprs_rx_debug[MISSED]) {
        reset_decoder();
    }
    int minimum = samples[0];
    int maximum = minimum;
    for (int i = 1; i < count; i++) {
        if (samples[i] < minimum) {
            minimum = samples[i];
        }
        if (samples[i] > maximum) {
            maximum = samples[i];
        }
    }
    aprs_rx_debug[AUDIO_SPAN] = (uint32_t)(maximum - minimum);
    aprs_demod_feed(samples, (unsigned)count, receive_packet);
}

static const afrx_ops_t receiver = {
    .bw = AFREC_BW_NXDN, // the modem's recording with de-emphasis, with its band-pass off
    .overlay = OVERLAY_NONE,
    .rx_init = reset_decoder,
    .samples = decode_samples,
    .stats = {
        .halves = &aprs_rx_debug[HALVES],
        .missed = &aprs_rx_debug[MISSED],
        .busy_us_max = &aprs_rx_debug[PEAK_US],
    },
};

bool aprs_rx_start(uint16_t number, uint32_t frequency, uint8_t config)
{
    listening = (channel_key_t){.frequency = frequency, .number = number, .config = config};
    if (!afrx_start(&receiver)) {
        aprs_rx_debug[START_FAILED]++;
        return false;
    }
    aprs_rx_debug[STARTS]++;
    return true;
}

void aprs_rx_stop(void)
{
    if (aprs_rx_active()) {
        afrx_stop();
    }
}

bool aprs_rx_active(void)
{
    return afrx_running(&receiver);
}

bool aprs_rx_latest(uint16_t number, uint32_t frequency, uint8_t config, char text[APRS_RX_TEXT_SIZE],
                    uint32_t *received_ms)
{
    char source[10];
    uint8_t payload[APRS_RX_INFO_SIZE];
    unsigned length = 0;

    taskENTER_CRITICAL();
    bool found = number != 0 && aprs_rx_last_packet.channel.number == number &&
                 aprs_rx_last_packet.channel.frequency == frequency && aprs_rx_last_packet.channel.config == config;
    if (found) {
        length = aprs_rx_last_packet.length;
        memcpy(source, aprs_rx_last_packet.source, sizeof(source));
        memcpy(payload, aprs_rx_last_packet.payload, length);
        *received_ms = aprs_rx_last_packet.received_ms;
    }
    taskEXIT_CRITICAL();
    if (found) {
        aprs_rx_format(text, source, payload, length);
    }
    return found;
}

int aprs_rx_count(void)
{
    taskENTER_CRITICAL();
    int count = history_count;
    taskEXIT_CRITICAL();
    return count;
}

int aprs_rx_history(aprs_rx_summary_t out[APRS_RX_HISTORY_SIZE])
{
    taskENTER_CRITICAL();
    int count = history_count;
    for (int i = 0; i < count; i++) {
        out[i] = history[history_slot((unsigned)i)].summary;
    }
    taskEXIT_CRITICAL();
    return count;
}

bool aprs_rx_message(uint32_t sequence, char text[APRS_RX_TEXT_SIZE])
{
    history_packet_t packet;

    taskENTER_CRITICAL();
    uint32_t offset = history_sequence - sequence;
    bool found = offset < (uint32_t)history_count;
    if (found) {
        packet = history[history_slot(offset)];
    }
    taskEXIT_CRITICAL();
    if (found) {
        aprs_rx_format(text, packet.summary.source, packet.payload, packet.length);
    }
    return found;
}
