/*
 * OpenDMR, presentation of incoming APRS packets on the channel screen.
 * APRS Protocol Reference, chapters 8–10: positions, compressed positions and Mic-E.
 */

#include <stdio.h>
#include <string.h>
#include "aprs_rx.h"

#define DETAILS_SIZE 32
#define MIC_E_HEADER_SIZE 9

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

static bool base91_value(const uint8_t *p, unsigned length, uint32_t *out)
{
    uint32_t value = 0;

    for (unsigned i = 0; i < length; i++) {
        if (!base91_digit(p[i])) {
            return false;
        }
        value = value * 91 + (p[i] - '!');
    }
    *out = value;
    return true;
}

// Bytes to the comment, or 0 if the position couldn't be recognized.
static unsigned position(const uint8_t *p, unsigned length, char coordinates[DETAILS_SIZE])
{
    if (length >= 19 && coordinate(p, 2, 'N', 'S') && symbol_table(p[8], false) &&
        coordinate(p + 9, 3, 'E', 'W') && p[18] >= '!' && p[18] <= '~') {
        snprintf(coordinates, DETAILS_SIZE, "%.8s %.9s", (const char *)p, (const char *)(p + 9));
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
        base91_digit(p[12]) && base91_value(p + 1, 4, &y) && base91_value(p + 5, 4, &x) &&
        y <= 180u * 380926u && x <= 360u * 190463u) {
        int32_t lat = 900000 - (int32_t)(((uint64_t)y * 10000 + 190463) / 380926);
        int32_t lon = (int32_t)(((uint64_t)x * 10000 + 95231) / 190463) - 1800000;
        unsigned north = (unsigned)(lat < 0 ? -lat : lat);
        unsigned east = (unsigned)(lon < 0 ? -lon : lon);

        snprintf(coordinates, DETAILS_SIZE, "%u.%04u%c %u.%04u%c", north / 10000, north % 10000,
                 lat < 0 ? 'S' : 'N', east / 10000, east % 10000, lon < 0 ? 'W' : 'E');
        return 13;
    }
    return 0;
}

static unsigned mic_e_device_suffix(uint8_t type, const uint8_t *p, unsigned length)
{
    if (!length) {
        return 0;
    }
    uint8_t version = p[length - 1];
    if (type == '>') {
        return version == '=' || version == '^' || version == '&';
    }
    if (type == ']') {
        return version == '=';
    }
    if ((type != '\x60' && type != '\'') || length < 2) {
        return 0;
    }

    // Published manufacturer/version pairs from aprs.org/aprs12/mic-e-types.txt.
    static const char suffixes[][3] = {
        "_ ", "_\"", "_#", "_$", "_%", "_(", "_)", "_0", "_1", "_3", " X",
        "(5", "(8", "|3", "|4", ":4", ":8",
    };
    for (unsigned i = 0; i < sizeof(suffixes) / sizeof(suffixes[0]); i++) {
        if (memcmp(p + length - 2, suffixes[i], 2) == 0) {
            return 2;
        }
    }
    return 0;
}

static unsigned mic_e_comment(const uint8_t *payload, unsigned *length, char altitude[DETAILS_SIZE])
{
    unsigned start = MIC_E_HEADER_SIZE;
    if (*length == start) {
        return start;
    }

    uint8_t type = payload[start];
    if (type == 0x1D) {
        return *length; // Early Mic-E used this flag for binary telemetry.
    }
    while (*length > start && (payload[*length - 1] == '\r' || payload[*length - 1] == '\n')) {
        (*length)--;
    }
    if (*length == start) {
        return start;
    }

    if (type == ' ' || type == '>' || type == ']' || type == '\x60' || type == '\'') {
        start++;
    }
    unsigned suffix = mic_e_device_suffix(type, payload + start, *length - start);
    *length -= suffix;

    // The two modern type bytes formerly marked reports made entirely of hex telemetry.
    unsigned remaining = *length - start;
    if (!suffix && ((type == '\x60' && remaining == 4) || (type == '\'' && remaining == 10))) {
        bool hex = true;
        for (unsigned i = start; i < *length; i++) {
            uint8_t c = payload[i];
            hex &= digit(c) || ((c | 0x20) >= 'a' && (c | 0x20) <= 'f');
        }
        if (hex) {
            return *length;
        }
    }

    uint32_t value;
    if (remaining >= 4 && payload[start + 3] == '}' && base91_value(payload + start, 3, &value)) {
        snprintf(altitude, DETAILS_SIZE, "Alt. %ld m", (long)value - 10000L);
        start += 4;
    }
    return start;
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

// Read a complete UTF-8 scalar from a length-delimited AX.25 information field.
static unsigned read_utf8(const uint8_t *p, unsigned length, uint32_t *code)
{
    uint32_t c = p[0];
    if (c < 0x80) {
        *code = c;
        return 1;
    }
    if (c < 0xC2 || c > 0xF4) {
        return 0;
    }
    unsigned size = (c < 0xE0) ? 2 : (c < 0xF0) ? 3 : 4;
    if (size > length) {
        return 0;
    }
    // Lead octets and the first continuation exclude overlong forms, surrogates and values above U+10FFFF.
    if ((c == 0xE0 && p[1] < 0xA0) || (c == 0xED && p[1] > 0x9F) ||
        (c == 0xF0 && p[1] < 0x90) || (c == 0xF4 && p[1] > 0x8F)) {
        return 0;
    }
    c &= 0x7F >> size;
    for (unsigned i = 1; i < size; i++) {
        if ((p[i] & 0xC0) != 0x80) {
            return 0;
        }
        c = (c << 6) | (p[i] & 0x3F);
    }
    *code = c;
    return size;
}

static uint32_t western_code(uint8_t c)
{
    // Windows-1252 has printable characters in Latin-1's C1 control range.
    static const uint16_t c1[] = {
        0x20AC, '?',    0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
        0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, '?',    0x017D, '?',
        '?',    0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, '?',    0x017E, 0x0178,
    };
    return c < 0xA0 ? c1[c - 0x80] : c;
}

static uint32_t compose_accent(uint32_t c, uint8_t mark)
{
    // Accents used in Spanish and Portuguese, when a sender uses combining characters.
    static const struct {
        uint8_t base, mark, upper;
    } accents[] = {
        {'a', 0x80, 0xC0},                     // grave
        {'a', 0x81, 0xC1}, {'e', 0x81, 0xC9}, {'i', 0x81, 0xCD},
        {'o', 0x81, 0xD3}, {'u', 0x81, 0xDA}, // acute
        {'a', 0x82, 0xC2}, {'e', 0x82, 0xCA}, {'o', 0x82, 0xD4}, // circumflex
        {'a', 0x83, 0xC3}, {'n', 0x83, 0xD1}, {'o', 0x83, 0xD5}, // tilde
        {'u', 0x88, 0xDC},                     // diaeresis
        {'c', 0xA7, 0xC7},                     // cedilla
    };
    for (unsigned i = 0; i < sizeof(accents) / sizeof(accents[0]); i++) {
        if (accents[i].base == (c | 0x20) && accents[i].mark == mark) {
            return accents[i].upper + (c >= 'a' ? 0x20 : 0);
        }
    }
    return 0;
}

static const char *display_text(uint32_t code)
{
    switch (code) {
        case '\t': case '\r': case '\n': case 0xA0: case 0x202F: return " ";
        case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: return "-";
        case 0x2018: case 0x2019: case 0x201A: return "'";
        case 0x201C: case 0x201D: case 0x201E: return "\"";
        case 0x2022: return "*";
        case 0x2026: return "...";
        case 0x20AC: return "EUR";
        case 0xFEFF: case 0xFE0E: case 0xFE0F: return "";
        default: return (code < 0x20 || (code >= 0x7F && code < 0xA0)) ? "?" : NULL;
    }
}

static unsigned write_utf8(char out[4], uint32_t code)
{
    if (code < 0x80) {
        out[0] = (char)code;
        return 1;
    }
    unsigned size = (code < 0x800) ? 2 : (code < 0x10000) ? 3 : 4;
    for (unsigned i = size - 1; i > 0; i--) {
        out[i] = (char)(0x80 | (code & 0x3F));
        code >>= 6;
    }
    out[0] = (char)((0xFF << (8 - size)) | code);
    return size;
}

static void append_payload(char text[APRS_RX_TEXT_SIZE], unsigned used, const uint8_t *payload, unsigned length,
                           bool western_fallback)
{
    for (unsigned i = 0; i < length && used < APRS_RX_TEXT_SIZE - 1;) {
        const uint8_t *bytes = payload + i;
        uint32_t code;
        unsigned size = read_utf8(bytes, length - i, &code);
        if (size == 0) {
            code = western_fallback ? western_code(*bytes) : '?';
            size = 1;
        }
        i += size;
        if (((code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z')) &&
            i + 1 < length && payload[i] == 0xCC) {
            uint32_t composed = compose_accent(code, payload[i + 1]);
            if (composed) {
                code = composed;
                i += 2;
            }
        }

        char utf8[4];
        const char *visible = display_text(code);
        unsigned count;
        if (visible) {
            count = (unsigned)strlen(visible);
        } else {
            count = write_utf8(utf8, code);
            visible = utf8;
        }
        if (count >= APRS_RX_TEXT_SIZE - used) {
            break;
        }
        memcpy(text + used, visible, count);
        used += count;
    }
    text[used] = 0;
}

void aprs_rx_format(char text[APRS_RX_TEXT_SIZE], const char *source, const uint8_t *payload, unsigned length)
{
    char details[DETAILS_SIZE] = {0};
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
            unsigned header = position(payload + start, length - start, details);

            start = header ? start + header : 0;
        } else if (payload[0] == '>') {
            start = (length >= 8 && payload[7] == 'z' && timestamp(payload + 1)) ? 8 : 1;
        } else if ((payload[0] == '\x60' || payload[0] == '\'') && length >= MIC_E_HEADER_SIZE &&
                   payload[7] >= '!' && payload[7] <= '~' && symbol_table(payload[8], false)) {
            start = mic_e_comment(payload, &length, details);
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
    // Treat undecodable octets as legacy text only after recognizing the APRS data type.
    bool recognized_text = start != 0;
    while (start < length && (payload[start] == ' ' || payload[start] == '\t')) {
        start++;
    }
    while (length > start && (payload[length - 1] == ' ' || payload[length - 1] == '\r' || payload[length - 1] == '\n')) {
        length--;
    }
    if (length > start) {
        append_payload(text, used, payload + start, length - start, recognized_text);
    }
    unsigned end = (unsigned)strlen(text);
    if (details[0]) {
        if (end + (end > used ? 3 : 0) + strlen(details) < APRS_RX_TEXT_SIZE) {
            snprintf(text + end, APRS_RX_TEXT_SIZE - end, "%s%s", end > used ? " | " : "", details);
        }
    } else if (mic_e && end == used) {
        snprintf(text + end, APRS_RX_TEXT_SIZE - end, "Mic-E");
    }
}
