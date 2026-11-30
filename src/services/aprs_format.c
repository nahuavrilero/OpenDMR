/*
 * OpenDMR, presentation of incoming APRS packets on the channel screen.
 * APRS Protocol Reference, chapters 8–10: positions, compressed positions and Mic-E.
 */

#include <stdio.h>
#include <string.h>
#include "aprs_rx.h"

#define COORDINATE_SIZE 32

static bool digit(uint8_t c)
{
    return c >= '0' && c <= '9';
}

static bool base91_digit(uint8_t c)
{
    return c >= '!' && c <= '{';
}

static bool symbol_table(uint8_t c, bool compressed)
{
    return c == '/' || c == '\\' || (c >= 'A' && c <= 'Z') ||
           (compressed ? (c >= 'a' && c <= 'j') : digit(c));
}

static bool coordinate(const uint8_t *p, unsigned degrees, uint8_t positive, uint8_t negative)
{
    for (unsigned i = 0; i < degrees; i++) {
        if (!digit(p[i])) {
            return false;
        }
    }
    // Minutes may contain spaces to mark position ambiguity. Preserve them in the display.
    return (digit(p[degrees]) || p[degrees] == ' ') && (digit(p[degrees + 1]) || p[degrees + 1] == ' ') &&
           p[degrees + 2] == '.' && (digit(p[degrees + 3]) || p[degrees + 3] == ' ') &&
           (digit(p[degrees + 4]) || p[degrees + 4] == ' ') &&
           (p[degrees + 5] == positive || p[degrees + 5] == negative);
}

static bool base91_value(const uint8_t *p, uint32_t *out)
{
    uint32_t value = 0;

    for (unsigned i = 0; i < 4; i++) {
        if (!base91_digit(p[i])) {
            return false;
        }
        value = value * 91 + (p[i] - '!');
    }
    *out = value;
    return true;
}

// Bytes to the comment, or 0 if the position couldn't be recognized.
static unsigned position(const uint8_t *p, unsigned length, char coordinates[COORDINATE_SIZE])
{
    if (length >= 19 && coordinate(p, 2, 'N', 'S') && symbol_table(p[8], false) &&
        coordinate(p + 9, 3, 'E', 'W') && p[18] >= '!' && p[18] <= '~') {
        snprintf(coordinates, COORDINATE_SIZE, "%.8s %.9s", (const char *)p, (const char *)(p + 9));
        const uint8_t *extension = p + 19;
        // The optional ccc/sss course and speed sit in front of the comment.
        if (length >= 26 && digit(extension[0]) && digit(extension[1]) && digit(extension[2]) &&
            extension[3] == '/' && digit(extension[4]) && digit(extension[5]) && digit(extension[6])) {
            return 26;
        }
        return 19;
    }

    uint32_t y, x;
    if (length >= 13 && symbol_table(p[0], true) && p[9] >= '!' && p[9] <= '~' &&
        (base91_digit(p[10]) || p[10] == ' ') && (base91_digit(p[11]) || p[11] == ' ') &&
        base91_digit(p[12]) && base91_value(p + 1, &y) && base91_value(p + 5, &x) &&
        y <= 180u * 380926u && x <= 360u * 190463u) {
        int32_t lat = 900000 - (int32_t)(((uint64_t)y * 10000 + 190463) / 380926);
        int32_t lon = (int32_t)(((uint64_t)x * 10000 + 95231) / 190463) - 1800000;
        unsigned north = (unsigned)(lat < 0 ? -lat : lat);
        unsigned east = (unsigned)(lon < 0 ? -lon : lon);

        snprintf(coordinates, COORDINATE_SIZE, "%u.%04u%c %u.%04u%c", north / 10000, north % 10000,
                 lat < 0 ? 'S' : 'N', east / 10000, east % 10000, lon < 0 ? 'W' : 'E');
        return 13;
    }
    return 0;
}

static bool timestamp(const uint8_t *p)
{
    for (unsigned i = 0; i < 6; i++) {
        if (!digit(p[i])) {
            return false;
        }
    }
    return p[6] == 'z' || p[6] == '/' || p[6] == 'h';
}

static void append_payload(char text[APRS_RX_TEXT_SIZE], unsigned used, const uint8_t *payload, unsigned length)
{
    for (unsigned i = 0; i < length && used < APRS_RX_TEXT_SIZE - 1; i++) {
        uint8_t c = payload[i];

        // Latin-1 letters in UTF-8 include the accented characters in the radio's built-in font.
        if (i + 1 < length && ((c == 0xC2 && payload[i + 1] >= 0xA0 && payload[i + 1] <= 0xBF) ||
                               (c == 0xC3 && payload[i + 1] >= 0x80 && payload[i + 1] <= 0xBF))) {
            if (used + 2 >= APRS_RX_TEXT_SIZE) {
                break;
            }
            text[used++] = (char)c;
            text[used++] = (char)payload[++i];
        } else {
            text[used++] = (c >= 32 && c <= 126) ? (char)c : ((c == '\t' || c == '\r' || c == '\n') ? ' ' : '?');
        }
    }
    text[used] = 0;
}

void aprs_rx_format(char text[APRS_RX_TEXT_SIZE], const char *source, const uint8_t *payload, unsigned length)
{
    char coordinates[COORDINATE_SIZE] = {0};
    unsigned start = 0;
    bool mic_e = false;

    if (length) {
        switch (payload[0]) {
            case '!':
            case '=':
                start = 1;
                break;
            case '/':
            case '@':
                if (length >= 8 && timestamp(payload + 1)) {
                    start = 8;
                }
                break;
            default:
                break;
        }
        if (start) {
            unsigned header = position(payload + start, length - start, coordinates);

            start = header ? start + header : 0;
        } else if (payload[0] == '>') {
            start = (length >= 8 && payload[7] == 'z' && timestamp(payload + 1)) ? 8 : 1;
        } else if ((payload[0] == '\x60' || payload[0] == '\'') && length >= 9 &&
                   payload[7] >= '!' && payload[7] <= '~' && symbol_table(payload[8], false)) {
            start = 9;
            mic_e = true;
        }
    }

    char addressee[10] = {0};
    if (length >= 11 && payload[0] == ':' && payload[10] == ':') {
        unsigned n = 9;
        bool printable = true;

        while (n && payload[n] == ' ') {
            n--;
        }
        for (unsigned i = 1; i <= n; i++) {
            printable &= payload[i] >= ' ' && payload[i] <= '~';
        }
        if (n && printable) {
            memcpy(addressee, payload + 1, n);
            start = 11;
        }
    }
    unsigned used = (unsigned)snprintf(text, APRS_RX_TEXT_SIZE, "%.9s%s%s: ", source,
                                       addressee[0] ? ">" : "", addressee);
    while (start < length && (payload[start] == ' ' || payload[start] == '\t')) {
        start++;
    }
    while (length > start && (payload[length - 1] == ' ' || payload[length - 1] == '\r' || payload[length - 1] == '\n')) {
        length--;
    }
    if (length > start) {
        append_payload(text, used, payload + start, length - start);
    }
    unsigned end = (unsigned)strlen(text);
    if (coordinates[0]) {
        if (end + (end > used ? 3 : 0) + strlen(coordinates) < APRS_RX_TEXT_SIZE) {
            snprintf(text + end, APRS_RX_TEXT_SIZE - end, "%s%s", end > used ? " | " : "", coordinates);
        }
    } else if (mic_e && end == used) {
        snprintf(text + end, APRS_RX_TEXT_SIZE - end, "Mic-E");
    }
}
