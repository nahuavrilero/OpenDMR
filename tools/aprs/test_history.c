/* Host test for the radio's APRS history, with the hardware and demodulator stubbed. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "afrx.h"
#include "aprs_demod.h"
#include "aprs_rx.h"
#include "systime.h"
#include "ui.h"

static const afrx_ops_t *receiver;
static const char *source, *info;
static uint32_t now;

bool afrx_start(const afrx_ops_t *ops)
{
    receiver = ops;
    return true;
}

void afrx_stop(void) { receiver = NULL; }
bool afrx_running(const afrx_ops_t *ops) { return receiver == ops; }
uint32_t systime_get_ms(void) { return now; }
bool ui_post(const ui_event_t *event) { return event->type == UI_EVENT_DATA; }
void aprs_demod_reset(void) {}

void aprs_demod_feed(const int16_t *samples, unsigned count, aprs_packet_fn packet)
{
    (void)samples;
    assert(count == 1);
    packet(source, (const uint8_t *)info, (unsigned)strlen(info));
}

static void receive(const char *callsign, const char *payload)
{
    int16_t sample = 0;

    source = callsign;
    info = payload;
    now++;
    receiver->samples(&sample, 1);
}

int main(void)
{
    const uint32_t frequency = 14439000;
    char text[APRS_RX_TEXT_SIZE];
    uint32_t received;
    aprs_rx_summary_t stations[APRS_RX_HISTORY_SIZE];

    assert(aprs_rx_start(1, frequency, 1));
    assert(!aprs_rx_latest(1, frequency, 1, text, &received));
    receive("K4DEMO", ">Version 1");
    receive("K4DEMO-1", ">Other SSID");
    receive("K4DEMO", ">Version 2");
    assert(aprs_rx_count() == 2);
    assert(aprs_rx_history(stations) == 2);
    assert(strcmp(stations[0].source, "K4DEMO") == 0 && stations[0].received_ms == now);
    assert(aprs_rx_message("K4DEMO", text, &received));
    assert(strcmp(text, "K4DEMO: Version 2") == 0 && received == now);
    assert(aprs_rx_latest(1, frequency, 1, text, &received));
    assert(!aprs_rx_latest(1, frequency, 2, text, &received));
    assert(!aprs_rx_latest(1, frequency + 1, 1, text, &received));

    aprs_rx_stop();
    assert(aprs_rx_start(2, frequency, 1));
    for (unsigned i = 0; i < APRS_RX_HISTORY_SIZE; i++) {
        char call[7];
        snprintf(call, sizeof(call), "A%u", i);
        receive(call, ">New station");
    }
    assert(aprs_rx_count() == APRS_RX_HISTORY_SIZE);
    assert(!aprs_rx_message("K4DEMO-1", text, &received));
    assert(!aprs_rx_latest(1, frequency, 1, text, &received));
    assert(aprs_rx_latest(2, frequency, 1, text, &received));
    assert(strcmp(text, "A9: New station") == 0 && received == now);
    receive("A0", ">Refreshed");
    receive("NEW", ">New station");
    assert(aprs_rx_count() == APRS_RX_HISTORY_SIZE);
    assert(!aprs_rx_message("A1", text, &received));
    assert(aprs_rx_message("A0", text, &received));
    assert(strcmp(text, "A0: Refreshed") == 0 && received == now - 1);
}
