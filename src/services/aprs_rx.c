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
static channel_key_t last_channel;
static uint32_t missed;

typedef struct {
    aprs_rx_summary_t summary;
    uint16_t length;
    uint8_t payload[APRS_RX_INFO_SIZE];
} history_packet_t;

static history_packet_t history[APRS_RX_HISTORY_SIZE];
static const history_packet_t *aprs_rx_last_packet; // points to the raw bytes kept in history
static uint8_t history_order[APRS_RX_HISTORY_SIZE]; // slot indices, newest first
static uint8_t history_count;

// The caller holds the critical section.
static unsigned history_find(const char *source)
{
    unsigned pos = 0;

    while (pos < history_count && strcmp(history[history_order[pos]].summary.source, source) != 0) {
        pos++;
    }
    return pos;
}

static history_packet_t *history_update(const char *source)
{
    unsigned pos = history_find(source);
    uint8_t slot;

    if (pos < history_count) {
        slot = history_order[pos];
    } else if (history_count < APRS_RX_HISTORY_SIZE) {
        slot = history_count++;
    } else {
        slot = history_order[--pos];
    }
    // Move the slot to the front without copying the packet payloads.
    memmove(history_order + 1, history_order, pos);
    history_order[0] = slot;
    return &history[slot];
}

// Read the counter words over the cable with dm32dbg.py and the addresses from this build's ELF.
enum { STARTS, START_FAILED, HALVES, MISSED, PEAK_US, AUDIO_SPAN, PACKETS };
volatile uint32_t aprs_rx_debug[7];

static void receive_packet(const char *source, const uint8_t *payload, unsigned length)
{
    size_t source_size = strlen(source) + 1;

    taskENTER_CRITICAL();
    history_packet_t *packet = history_update(source);
    packet->summary.received_ms = systime_get_ms();
    memcpy(packet->summary.source, source, source_size);
    packet->length = (uint16_t)length;
    memcpy(packet->payload, payload, length);
    last_channel = listening;
    aprs_rx_last_packet = packet;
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

// Take only the bytes in use while the history is locked. Format text after unlocking.
static void snapshot(history_packet_t *out, const history_packet_t *packet)
{
    out->summary = packet->summary;
    out->length = packet->length;
    memcpy(out->payload, packet->payload, packet->length);
}

bool aprs_rx_latest(uint16_t number, uint32_t frequency, uint8_t config, char text[APRS_RX_TEXT_SIZE],
                    uint32_t *received_ms)
{
    history_packet_t packet;

    taskENTER_CRITICAL();
    bool found = aprs_rx_last_packet && number != 0 && last_channel.number == number &&
                 last_channel.frequency == frequency && last_channel.config == config;
    if (found) {
        snapshot(&packet, aprs_rx_last_packet);
    }
    taskEXIT_CRITICAL();
    if (found) {
        aprs_rx_format(text, packet.summary.source, packet.payload, packet.length);
        *received_ms = packet.summary.received_ms;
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
        out[i] = history[history_order[i]].summary;
    }
    taskEXIT_CRITICAL();
    return count;
}

bool aprs_rx_message(const char *source, char text[APRS_RX_TEXT_SIZE], uint32_t *received_ms)
{
    history_packet_t packet;

    taskENTER_CRITICAL();
    unsigned pos = history_find(source);
    bool found = pos < history_count;
    if (found) {
        snapshot(&packet, &history[history_order[pos]]);
    }
    taskEXIT_CRITICAL();
    if (found) {
        aprs_rx_format(text, packet.summary.source, packet.payload, packet.length);
        *received_ms = packet.summary.received_ms;
    }
    return found;
}
