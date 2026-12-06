/*
 * Copyright (C) 2026 Junqiang Shi, VA3BPF / BG8AM
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 *    following disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
 *    products derived from this software without specific prior written permission.
 *
 * 4. Use of this source code or binary releases for commercial purposes is strictly forbidden without the written
 *    permission of the copyright holder. This includes, without limitation, incorporation in a commercial product or
 *    incorporation into a product or project which allows commercial use.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "text.h"
#include <string.h>

// Layout of docs/ui-design.md 5.1, in LCD pixels. The zone line starts at y 44: the OpenGD77 header redraw clears and sends
// the LCD rows above 40.
#define ZONE_Y 44
// The rows from ZONE_Y: zone, name, RX, TX, the separator and the talk group / tone line, the last heard callers (two
// rows, no title: the history icon on each says what they are), to the S meter (250). Rows left out give their room
// to the name (layout.c)
enum { ROW_ZONE, ROW_NAME, ROW_RX, ROW_TX, ROW_LINE, ROW_RECENT, ROWS };
static const int16_t row_heights[ROWS] = {24, 44, 30, 32, 34, 44};
#define LINE_TEXT_Y       10 // in the line's row: the text under the separator (the VFO screen's TONE_Y - LINE_Y)
#define FREQ_CHIP_H       19
#define FREQ_CHIP_PAD     4
#define RECENT_ROW_HEIGHT 22

// Match the split RX/TX label widths so the two frequencies line up.
static void draw_frequency(int32_t y, const char *frequency, bool tx, bool simplex)
{
    const font_t *font = &font_roboto22;
    const char *rx = simplex ? "TX/RX" : text(TEXT_UI_RX);
    const char *label = tx ? text(TEXT_UI_TX) : rx;
    int32_t rx_w = font_text_width(&font_roboto17_bold, rx);
    int32_t tx_w = font_text_width(&font_roboto17_bold, text(TEXT_UI_TX));
    int32_t chip_w = ((rx_w > tx_w) ? rx_w : tx_w) + (2 * FREQ_CHIP_PAD);
    int32_t cap = (font->ascent * 3) / 4;                                // the digits' height
    int32_t chip_y = y + font->ascent - cap - ((FREQ_CHIP_H - cap) / 2); // the label centred on the digits
    int32_t end;

    draw_fill_rect(WIDGET_MARGIN, chip_y, chip_w, FREQ_CHIP_H, (tx ? THEME_COLOUR_TX : THEME_COLOUR_RX));
    draw_text(WIDGET_MARGIN + (chip_w / 2), chip_y + ((FREQ_CHIP_H - font_roboto17_bold.line_height) / 2), label,
              &font_roboto17_bold, FONT_ALIGN_CENTER, (tx ? THEME_COLOUR_WHITE : THEME_COLOUR_BACKGROUND));
    end = font_draw_text(WIDGET_MARGIN + chip_w + 8, y, frequency, font, FONT_ALIGN_LEFT,
                         theme_colour(THEME_COLOUR_TEXT));
    draw_text(end + 6, y + font->ascent - font_roboto17.ascent, "MHz", &font_roboto17, FONT_ALIGN_LEFT,
              THEME_COLOUR_TEXT_LABEL);
}

static void draw_status_row(int32_t y, const char *left, const char *right, theme_colour_t right_colour)
{
    int32_t width = FB_WIDTH - (2 * WIDGET_MARGIN);
    int32_t right_width = right ? font_text_width(&font_roboto17, right) : 0;

    if (right_width > 0) {
        int32_t column = (right_width < width / 2) ? right_width : width / 2;

        draw_text_fitted(FB_WIDTH - WIDGET_MARGIN - column, y, right, &font_roboto17, column, right_colour);
        width -= column + 8;
    }
    draw_text_fitted(WIDGET_MARGIN, y, left, &font_roboto17, width, THEME_COLOUR_TEXT);
}

static void draw_analog(int32_t y, int32_t step, const channel_panel_data_t *data)
{
    if (data->rx_dbm) {
        draw_status_row(y, data->rx_dbm, data->rx_state, data->rx_state_colour);
        y += step;
    }
    if (data->rx_history[0]) {
        int32_t x = WIDGET_MARGIN +
                    icons_draw(WIDGET_MARGIN, y, ICONS_HISTORY, THEME_COLOUR_TEXT_LABEL) + 4;
        int32_t middle = FB_WIDTH / 2 + 12;

        draw_text_fitted(x, y + 1, data->rx_history[0], &font_roboto14, middle - x - 6, THEME_COLOUR_TEXT_SECOND);
        if (data->rx_history[1]) {
            draw_text_fitted(middle, y + 1, data->rx_history[1], &font_roboto14,
                             FB_WIDTH - WIDGET_MARGIN - middle, THEME_COLOUR_TEXT_SECOND);
        }
        y += step;
    }
    if (data->aprs_status) {
        draw_status_row(y, data->aprs_status, data->aprs_mode, THEME_COLOUR_TEXT_LABEL);
    }
}

#define PACKET_PAGE_SIZE 64

static const char *packet_page_end(const char *start, int32_t width)
{
    const char *p = start;
    const char *last_break = NULL;

    while (*p) {
        const char *next = p;
        uint32_t code = font_utf8_next(&next);
        char glyph[5] = {0};

        if (next - start >= PACKET_PAGE_SIZE) {
            break;
        }
        memcpy(glyph, p, (size_t)(next - p));
        int32_t advance = font_text_width(&font_roboto17, glyph);
        if (advance > width) {
            break;
        }
        width -= advance;
        if (code == ' ' || code == '-') {
            last_break = next;
        }
        p = next;
    }
    return (*p && last_break && p - last_break <= 7) ? last_break : p;
}

static void draw_packet(int32_t y, const char *packet, uint32_t page)
{
    const int32_t width = FB_WIDTH - 2 * WIDGET_MARGIN;
    unsigned pages = 0;

    for (const char *p = packet; *p; p = packet_page_end(p, width)) {
        pages++;
    }
    if (!pages) {
        return;
    }
    const char *start = packet;
    for (unsigned i = page % pages; i > 0; i--) {
        start = packet_page_end(start, width);
    }
    size_t length = (size_t)(packet_page_end(start, width) - start);
    char line[PACKET_PAGE_SIZE];

    memcpy(line, start, length);
    line[length] = 0;
    draw_text(WIDGET_MARGIN, y, line, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);
}

void channel_panel_draw(const channel_panel_data_t *data)
{
    static const font_t *const name_fonts[] = {&font_roboto44_bold, &font_roboto32_bold};
    const int32_t x = WIDGET_MARGIN;
    const int32_t analog_rows = (data->rx_dbm != NULL) + (data->rx_history[0] != NULL) + (data->aprs_status != NULL);
    layout_row_t rows[ROWS];

    for (int i = 0; i < ROWS; i++) {
        static const uint8_t removed_by[ROWS] = {CHANNEL_PANEL_ZONE,        0, CHANNEL_PANEL_FREQUENCIES,
                                                 CHANNEL_PANEL_FREQUENCIES, CHANNEL_PANEL_LINE,
                                                 CHANNEL_PANEL_RECENT_ROWS};

        rows[i].height = row_heights[i];
        rows[i].removed = ((data->removed & removed_by[i]) != 0);
    }
    if (analog_rows > 0) {
        rows[ROW_RECENT].removed = false;
        if (analog_rows == 3) {
            // Make room for the APRS line by tightening the spacing between the frequencies and the tone.
            rows[ROW_RX].height -= 5;
            rows[ROW_TX].height -= 7;
            rows[ROW_RECENT].height += 12;
        } else if (analog_rows == 1) {
            rows[ROW_RECENT].height -= RECENT_ROW_HEIGHT;
            rows[ROW_NAME].height += RECENT_ROW_HEIGHT;
        }
    }
    int32_t name_height = layout_column(rows, ROWS, ROW_NAME, ZONE_Y);

    if (data->zone && !rows[ROW_ZONE].removed) {
        draw_text(x, rows[ROW_ZONE].y, data->zone, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
    }

    if (data->name) {
        layout_text(data->name, name_fonts, 2, x, rows[ROW_NAME].y, FB_WIDTH - (2 * WIDGET_MARGIN), name_height,
                    THEME_COLOUR_TEXT);
    }

    if (data->frequency && !rows[ROW_RX].removed) {
        draw_frequency(rows[ROW_RX].y, data->frequency, false, data->simplex);
    }
    if (data->tx_frequency && !rows[ROW_TX].removed) {
        draw_frequency(rows[ROW_TX].y, data->tx_frequency, true, false);
    }

    const int32_t separator_y = rows[ROW_LINE].y;
    const int32_t line_y = separator_y + LINE_TEXT_Y;

    if (!rows[ROW_LINE].removed && data->line_packet) {
        draw_hline(x, separator_y, FB_WIDTH - (2 * WIDGET_MARGIN), THEME_COLOUR_LINE);
        draw_packet(separator_y + (rows[ROW_LINE].height - font_roboto17.line_height) / 2,
                    data->line_packet, data->line_packet_page);
    } else if (!rows[ROW_LINE].removed && ((data->line_icon < ICONS_COUNT) || data->line_right)) {
        const font_t *font = &font_roboto20;
        int32_t lx = x;

        draw_hline(x, separator_y, FB_WIDTH - (2 * WIDGET_MARGIN), THEME_COLOUR_LINE);

        if (data->line_icon < ICONS_COUNT) {
            lx += icons_draw(lx, line_y + ((font->line_height - ICONS_SIZE) / 2) + 2, data->line_icon,
                             THEME_COLOUR_TEXT_LABEL) +
                  8;
        }

        if (data->line_text && !data->line_right && !data->line_detail) {
            int32_t available = FB_WIDTH - WIDGET_MARGIN - lx;
            const font_t *fitted = (font_text_width(font, data->line_text) <= available) ? font : &font_roboto17;
            draw_text_fitted(lx, line_y + font->ascent - fitted->ascent, data->line_text, fitted, available,
                             THEME_COLOUR_TEXT);
        } else if (data->line_text) {
            lx = font_draw_text(lx, line_y, data->line_text, font, FONT_ALIGN_LEFT, theme_colour(THEME_COLOUR_TEXT)) +
                 10;
        }

        if (data->line_detail) {
            draw_text(lx, line_y + 2, data->line_detail, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
        }

        if (data->line_right && data->line_right_squelch) {
            int32_t text_x = FB_WIDTH - WIDGET_MARGIN - font_text_width(&font_roboto17, data->line_right);

            icons_draw(text_x - 4 - ICONS_SQUELCH_WIDTH, line_y + ((font->line_height - ICONS_SIZE) / 2) + 2,
                       ICONS_SQUELCH, THEME_COLOUR_TEXT_LABEL);
        }
        if (data->line_right) {
            draw_text(FB_WIDTH - WIDGET_MARGIN, line_y + 2, data->line_right, &font_roboto17, FONT_ALIGN_RIGHT,
                      THEME_COLOUR_TEXT_LABEL);
        }
    }

    if (analog_rows > 0) {
        draw_analog(rows[ROW_RECENT].y, (analog_rows == 3) ? 18 : RECENT_ROW_HEIGHT, data);
        return;
    }

    // The last heard callers: the line above is the channel's TX contact, not the caller's talk group, so each row
    // carries its own TG (or "PC"); the timeslot is already on the status bar
    for (uint8_t row = 0; !rows[ROW_RECENT].removed && (row < data->recent_count) && (row < CHANNEL_PANEL_RECENT);
         row++) {
        const char *name = data->recent[row];
        const char *detail = data->recent_detail[row];
        int32_t y = rows[ROW_RECENT].y + (row * RECENT_ROW_HEIGHT);
        int32_t lx = x;
        int32_t detail_width;
        int32_t name_width;

        if (!name) {
            continue;
        }
        lx += icons_draw(lx, y + ((font_roboto17.line_height - ICONS_SIZE) / 2) + 1, ICONS_HISTORY,
                         THEME_COLOUR_TEXT_LABEL) +
              8;
        detail_width = detail ? (font_text_width(&font_roboto14, detail) + 8) : 0;
        name_width = FB_WIDTH - WIDGET_MARGIN - lx - detail_width;
        if (name_width > 0) {
            draw_text_fitted(lx, y, name, &font_roboto17, name_width, THEME_COLOUR_TEXT);
        }
        if (detail) {
            draw_text(lx + name_width + 4, y + 3, detail, &font_roboto14, FONT_ALIGN_LEFT,
                      THEME_COLOUR_TEXT_SECOND);
        }
    }
}
