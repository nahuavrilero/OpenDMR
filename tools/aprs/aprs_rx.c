/* Host-side Bell 202 / AX.25 receiver for APRS audio. */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BAUD = 1200, MAX_PHASES = 40, MAX_FRAME = 330, MAX_BITS = MAX_FRAME * 10 + 8 };

typedef struct {
    unsigned clock;
    int last_tone;
    uint8_t shift;
    bool in_frame;
    size_t length;
    uint8_t bits[MAX_BITS];
} timing_t;

typedef struct {
    uint64_t last_end;
    size_t last_size;
    uint8_t last_frame[MAX_FRAME];
    unsigned count;
} results_t;

static uint32_t little_endian(const uint8_t *p, unsigned size)
{
    uint32_t value = 0;
    for (unsigned i = 0; i < size; i++) {
        value |= (uint32_t)p[i] << (8 * i);
    }
    return value;
}

/* Accept RIFF PCM and skip metadata chunks, including odd-byte padding. */
static bool wav_header(FILE *input, unsigned *rate, uint32_t *bytes)
{
    uint8_t header[12];
    if (fread(header, 1, sizeof(header), input) != sizeof(header) ||
        memcmp(header, "RIFF", 4) || memcmp(header + 8, "WAVE", 4)) {
        return false;
    }

    bool format = false;
    uint32_t remaining = little_endian(header + 4, 4);
    if (remaining < 4) {
        return false;
    }
    remaining -= 4;
    while (remaining >= 8 && fread(header, 1, 8, input) == 8) {
        remaining -= 8;
        uint32_t size = little_endian(header + 4, 4);
        uint32_t padding = size & 1;
        if (size > remaining || remaining - size < padding) {
            return false;
        }
        remaining -= size + padding;
        if (!memcmp(header, "data", 4)) {
            *bytes = size;
            return format && size % 2 == 0;
        }
        if (!memcmp(header, "fmt ", 4)) {
            uint8_t fields[16];
            if (size < sizeof(fields) || fread(fields, 1, sizeof(fields), input) != sizeof(fields)) {
                return false;
            }
            *rate = little_endian(fields + 4, 4);
            format = little_endian(fields, 2) == 1 && little_endian(fields + 2, 2) == 1 &&
                     little_endian(fields + 12, 2) == 2 && little_endian(fields + 14, 2) == 16 &&
                     *rate >= 8000 && *rate <= 48000;
            size -= sizeof(fields);
        }
        if (fseek(input, (long)(size + padding), SEEK_CUR)) {
            return false;
        }
    }
    return false;
}

static bool valid_fcs(const uint8_t *frame, size_t length)
{
    uint16_t crc = 0xffff;
    for (size_t i = 0; i < length; i++) {
        crc ^= frame[i];
        for (unsigned j = 0; j < 8; j++) {
            crc = (crc >> 1) ^ ((crc & 1) ? 0x8408 : 0);
        }
    }
    return crc == 0xf0b8;
}

static void print_address(const uint8_t *address)
{
    for (unsigned i = 0; i < 6 && (address[i] >> 1) != ' '; i++) {
        putchar(address[i] >> 1);
    }
    unsigned ssid = (address[6] >> 1) & 15;
    if (ssid) {
        printf("-%u", ssid);
    }
}

static void report(results_t *results, const uint8_t *frame, size_t size,
                   uint64_t end, unsigned window)
{
    size_t control = 0;
    unsigned addresses = 0;
    do {
        if (++addresses > 10 || control + 7 > size - 4) {
            return;
        }
        for (unsigned i = 0; i < 6; i++) {
            unsigned c = frame[control + i] >> 1;
            if ((frame[control + i] & 1) ||
                !(c == ' ' || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) {
                return;
            }
        }
        control += 7;
    } while (!(frame[control - 1] & 1));
    if (addresses < 2 || frame[control] != 0x03 || frame[control + 1] != 0xf0) {
        return;
    }

    /* Several clock phases can decode the same frame. Keep later repeats. */
    if (size == results->last_size && end - results->last_end <= 2 * window &&
        !memcmp(frame, results->last_frame, size)) {
        return;
    }
    results->last_end = end;
    results->last_size = size;
    memcpy(results->last_frame, frame, size);
    results->count++;

    print_address(frame + 7);
    putchar('>');
    print_address(frame);
    for (size_t i = 14; i < control; i += 7) {
        putchar(',');
        print_address(frame + i);
        if (frame[i + 6] & 0x80) {
            putchar('*');
        }
    }
    putchar(':');
    for (size_t i = control + 2; i < size - 2; i++) {
        if (frame[i] >= 32 && frame[i] < 127) {
            putchar(frame[i]);
        } else {
            printf("\\x%02X", frame[i]);
        }
    }
    putchar('\n');
}

static void finish_frame(const timing_t *timing, results_t *results, uint64_t end, unsigned window)
{
    uint8_t frame[MAX_FRAME] = {0};
    unsigned ones = 0;
    size_t bits = 0;
    for (size_t i = 0; i < timing->length - 8; i++) {
        unsigned bit = timing->bits[i];
        if (ones == 5 && bit == 0) {
            ones = 0;
            continue;
        }
        ones = bit ? ones + 1 : 0;
        if (ones > 5 || bits == MAX_FRAME * 8) {
            return;
        }
        frame[bits / 8] |= bit << (bits % 8);
        bits++;
    }
    if (bits >= 18 * 8 && bits % 8 == 0 && valid_fcs(frame, bits / 8)) {
        report(results, frame, bits / 8, end, window);
    }
}

static void receive_tone(timing_t *timing, int tone, results_t *results,
                         uint64_t end, unsigned window)
{
    if (timing->last_tone < 0) {
        timing->last_tone = tone;
        return;
    }
    unsigned bit = (tone == timing->last_tone);
    timing->last_tone = tone;
    timing->shift = (timing->shift >> 1) | (bit << 7);

    if (timing->length == MAX_BITS) {
        timing->in_frame = false;
        timing->length = 0;
    }
    if (timing->in_frame) {
        timing->bits[timing->length++] = bit;
    }
    if (timing->shift == 0x7e) {
        if (timing->in_frame && timing->length > 8) {
            finish_frame(timing, results, end, window);
        }
        timing->in_frame = true;
        timing->length = 0;
    }
}

static int decode(FILE *input, unsigned rate, uint32_t bytes)
{
    unsigned window = (rate + BAUD / 2) / BAUD;
    double sine[2][MAX_PHASES], cosine[2][MAX_PHASES];
    double samples[MAX_PHASES] = {0};
    timing_t phases[MAX_PHASES] = {0};
    results_t results = {0};
    unsigned start = 0;

    for (unsigned i = 0; i < window; i++) {
        phases[i].clock = i * rate / window;
        phases[i].last_tone = -1;
        for (unsigned tone = 0; tone < 2; tone++) {
            double angle = 6.283185307179586 * (tone ? 2200 : 1200) * i / rate;
            sine[tone][i] = sin(angle);
            cosine[tone][i] = cos(angle);
        }
    }
    for (uint64_t n = 0; n < bytes / 2; n++) {
        uint8_t pcm[2];
        if (fread(pcm, 1, 2, input) != 2) {
            fputs("Truncated WAV data\n", stderr);
            return 2;
        }
        uint32_t raw = little_endian(pcm, 2);
        samples[start] = raw < 32768 ? (double)raw : (double)raw - 65536;
        start = (start + 1) % window;
        if (n + 1 < window) {
            continue;
        }

        /* Compare quadrature energy over one symbol, then try all clock phases. */
        double power[2];
        for (unsigned tone = 0; tone < 2; tone++) {
            double x = 0, y = 0;
            for (unsigned i = 0; i < window; i++) {
                double sample = samples[(start + i) % window];
                x += sample * cosine[tone][i];
                y += sample * sine[tone][i];
            }
            power[tone] = x * x + y * y;
        }
        int tone = power[1] > power[0];
        for (unsigned i = 0; i < window; i++) {
            phases[i].clock += BAUD;
            if (phases[i].clock >= rate) {
                phases[i].clock -= rate;
                receive_tone(&phases[i], tone, &results, n, window);
            }
        }
    }
    fprintf(stderr, "%u valid AX.25 UI frame(s)\n", results.count);
    return results.count ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s input.wav\n", argv[0]);
        return 2;
    }
    FILE *input = fopen(argv[1], "rb");
    if (!input) {
        perror(argv[1]);
        return 2;
    }
    unsigned rate;
    uint32_t bytes;
    if (!wav_header(input, &rate, &bytes)) {
        fputs("Expected a mono 16-bit PCM WAV at 8–48 kHz\n", stderr);
        fclose(input);
        return 2;
    }
    int status = decode(input, rate, bytes);
    fclose(input);
    return status;
}
