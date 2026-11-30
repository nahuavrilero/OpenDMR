/*
 * OpenDMR, Bell 202 and AX.25 reception from 8 kHz FM audio.
 * As in tools/aprs/aprs_rx.c, use quadrature tone energy and try several clock phases.
 * Use fixed-point coefficients and unpack HDLC as it arrives so each phase only needs one frame buffer.
 */

#include <stdbool.h>
#include <string.h>
#include "aprs_demod.h"
#include "crc.h"

#define SAMPLE_RATE 8000
#define BAUD        1200
#define WINDOW      7
#define PHASES      4
#define FRAME_MAX   330 // eight digipeaters, address/control, 256-byte information and FCS
#define FRAME_MIN   18
#define FLAG        0x7E

// cos and sin at 1200 and 2200 Hz, each with its mean removed and scaled by 256.
static const int16_t coefficients[4][WINDOW] = {
    {244, 138, -91, -255, -219, -12, 195}, {4, 211, 247, 83, -147, -252, -146},
    {261, -35, -238, 121, 212, -176, -145}, {-10, 243, -89, -238, 140, 171, -217},
};

typedef struct {
    uint8_t frame[FRAME_MAX];
    uint16_t bits;
    uint16_t clock;
    int8_t last_tone;
    uint8_t shift;
    uint8_t held;
    uint8_t ones;
    bool open;
} phase_t;

static phase_t phases[PHASES + 1]; // fixed candidates plus a clock that tracks tone transitions
static int16_t window[2 * WINDOW]; // mirrored so the correlation always reads contiguous samples
static unsigned oldest;
static int previous_tone;
static uint32_t samples_seen;
static uint32_t last_end;
static uint16_t last_fcs;
static uint16_t last_length;
volatile uint32_t aprs_demod_debug[2];

static bool address_valid(const uint8_t *address)
{
    bool has_call = false;

    for (unsigned i = 0; i < 6; i++) {
        uint8_t c = address[i] >> 1;
        if ((address[i] & 1) || !(c == ' ' || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) {
            return false;
        }
        has_call |= c != ' ';
    }
    return has_call;
}

static void report(const phase_t *phase, aprs_packet_fn packet)
{
    unsigned size = phase->bits / 8;
    const uint8_t *frame = phase->frame;

    if (size < FRAME_MIN || (phase->bits % 8) != 0) {
        return;
    }
    if (crc16_add(&CRC16_AX25, CRC16_AX25.start, frame, size) != 0xF0B8) {
        aprs_demod_debug[1]++;
        return;
    }

    unsigned control = 0;
    do {
        if (control / 7 >= 10 || control + 7 > size - 4 || !address_valid(frame + control)) {
            return;
        }
        control += 7;
    } while (!(frame[control - 1] & 1));
    if (control < 14 || frame[control] != 0x03 || frame[control + 1] != 0xF0) {
        return;
    }
    unsigned length = size - control - 4;
    if (length > 256) {
        return;
    }

    // Multiple phases can recognize the same frame within a few samples.
    uint16_t fcs = (uint16_t)(frame[size - 2] | (frame[size - 1] << 8));
    if (size == last_length && fcs == last_fcs && samples_seen - last_end < 2 * WINDOW) {
        return;
    }
    last_length = (uint16_t)size;
    last_fcs = fcs;
    last_end = samples_seen;

    char source[10];
    unsigned n = 0;
    while (n < 6 && (frame[7 + n] >> 1) != ' ') {
        source[n] = (char)(frame[7 + n] >> 1);
        n++;
    }
    unsigned ssid = (frame[13] >> 1) & 15;
    if (ssid) {
        source[n++] = '-';
        if (ssid >= 10) {
            source[n++] = '1';
            ssid -= 10;
        }
        source[n++] = (char)('0' + ssid);
    }
    source[n] = 0;
    packet(source, frame + control + 2, length);
}

static void frame_bit(phase_t *phase, unsigned bit)
{
    if (phase->ones == 5 && !bit) {
        phase->ones = 0; // HDLC bit stuffing
        return;
    }
    phase->ones = bit ? phase->ones + 1 : 0;
    if (phase->ones > 5 || phase->bits == FRAME_MAX * 8) {
        phase->open = false;
        return;
    }
    unsigned pos = phase->bits % 8;
    uint8_t *byte = &phase->frame[phase->bits++ / 8];
    if (pos == 0) {
        *byte = 0;
    }
    *byte |= bit << pos;
}

static void receive_tone(phase_t *phase, int tone, aprs_packet_fn packet)
{
    if (phase->last_tone < 0) {
        phase->last_tone = (int8_t)tone;
        return;
    }
    unsigned bit = tone == phase->last_tone; // NRZI: transition is zero
    phase->last_tone = (int8_t)tone;
    unsigned old_bit = phase->shift & 1;
    phase->shift = (uint8_t)((phase->shift >> 1) | (bit << 7));
    if (phase->open) {
        // Keep eight bits out of the frame until we know they weren't its closing flag.
        if (phase->held == 8) {
            frame_bit(phase, old_bit);
        } else {
            phase->held++;
        }
    }
    if (phase->shift == FLAG) {
        aprs_demod_debug[0]++;
        if (phase->open && phase->held == 8) {
            report(phase, packet);
        }
        phase->open = true;
        phase->bits = 0;
        phase->held = 0;
        phase->ones = 0;
    }
}

void aprs_demod_reset(void)
{
    for (unsigned i = 0; i <= PHASES; i++) {
        phases[i].clock = (i * SAMPLE_RATE) / PHASES;
        phases[i].last_tone = -1;
        phases[i].shift = 0;
        phases[i].open = false;
    }
    oldest = 0;
    previous_tone = -1;
    samples_seen = 0;
    last_length = 0;
}

static void clock_tone(phase_t *phase, int tone, int step, aprs_packet_fn packet)
{
    phase->clock += step;
    if (phase->clock >= SAMPLE_RATE) {
        phase->clock -= SAMPLE_RATE;
        receive_tone(phase, tone, packet);
    }
}

void aprs_demod_feed(const int16_t *samples, unsigned count, aprs_packet_fn packet)
{
    for (unsigned n = 0; n < count; n++) {
        window[oldest] = window[oldest + WINDOW] = samples[n] >> 5;
        oldest = (oldest + 1 == WINDOW) ? 0 : oldest + 1;
        if (++samples_seen < WINDOW) {
            continue;
        }

        int32_t projection[4] = {0};
        for (unsigned i = 0; i < WINDOW; i++) {
            const int32_t sample = window[oldest + i];
            for (unsigned k = 0; k < 4; k++) {
                projection[k] += sample * coefficients[k][i];
            }
        }
        for (unsigned k = 0; k < 4; k++) {
            projection[k] >>= 8; // squared projections fit in 32 bits
        }
        int tone = (projection[2] * projection[2] + projection[3] * projection[3]) >
                   (projection[0] * projection[0] + projection[1] * projection[1]);
        for (unsigned i = 0; i < PHASES; i++) {
            clock_tone(&phases[i], tone, BAUD, packet);
        }
        int step = BAUD;
        if (tone != previous_tone) {
            // An observed transition is halfway between symbol decisions, rounded up to the next sample.
            int error = (SAMPLE_RATE - BAUD) / 2 - phases[PHASES].clock;
            if (error < -SAMPLE_RATE / 2) {
                error += SAMPLE_RATE;
            }
            step += error / 8;
        }
        clock_tone(&phases[PHASES], tone, step, packet);
        previous_tone = tone;
    }
}
