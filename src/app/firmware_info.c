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

/*
 * OpenDMR, screen: the firmware information (menuFirmwareInfoScreen.c, docs/ui-design.md): the name and git
 * version, when it was built, the chip, the model, and credits. UP / DOWN or the rotary scroll the rows.
 */

#include <stdio.h>
#include <string.h>
#include "widgets.h"
#include "draw.h"
#include "menus.h"
#include "trx.h"
#include "util.h"

#define STRINGIFY(x)  #x
#define XSTRINGIFY(x) STRINGIFY(x)
#define INFO_ROWS     9
#define MAX_SCROLL    (INFO_ROWS - LIST_VIEW_ROWS)

// "2026-11-03 21:45" from __DATE__ ("Nov  3 2026") and __TIME__ ("21:45:12"); this file is built every time
static void format_built(char *buffer, size_t size)
{
    static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *date = __DATE__;
    const char *found = strstr(months, (char[]){date[0], date[1], date[2], '\0'});
    int month = found ? (int)((found - months) / 3) + 1 : 0;
    int day = ((date[4] == ' ') ? 0 : (date[4] - '0')) * 10 + (date[5] - '0');

    snprintf(buffer, size, "%.4s-%02d-%02d %.5s", &date[7], month, day, __TIME__);
}

static bool handle(const ui_event_t *ev)
{
    int32_t step = (ev->type == UI_EVENT_ROTARY) ? ev->steps : 0;

    if ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT)) {
        if (ev->key == UI_KEY_UP) {
            step = -1;
        } else if (ev->key == UI_KEY_DOWN) {
            step = 1;
        }
    }
    if (step != 0) {
        int32_t *first = ui_state();
        const int32_t next = CLAMP(*first + step, 0, MAX_SCROLL);
        const bool changed = next != *first;

        *first = next;
        return changed;
    }
    list_handle_back(ev);
    return false;
}

static void draw(void)
{
    char built[32];
    char rf[24];
    uint16_t rf_id, rf_3d;
    const int32_t first = *ui_state();

    format_built(built, sizeof(built));
    // The RF chip found at power on, its ID and, when its synthesizer didn't lock (no transmitting), "no lock"
    trx_start_ids(&rf_id, &rf_3d);
    snprintf(rf, sizeof(rf), "%s %04X%s", trx_chip_name() ? trx_chip_name() : "?", (unsigned)rf_id,
             trx_locked() ? "" : " no lock");

    const struct {
        const char *name;
        const char *value;
    } rows[INFO_ROWS] = {
#if defined(GITVERSION)
        {"OpenDMR", XSTRINGIFY(GITVERSION)},
#else
        {"OpenDMR", NULL},
#endif
        {"Fork personalizado por", "Nahü"},
        {text(TEXT_BUILT), built},
        {text(TEXT_UI_CHIP), "HR_C7000"},
        {text(TEXT_UI_MODEL), "DM-32UV"},
        {"RF chip", rf},
        {text(TEXT_CREDITS), NULL},
        {"OpenGD77  OpenUV008", NULL},
        {"OpenDM32  FreeRTOS", NULL},
    };

    bars_draw_title(text(TEXT_FIRMWARE_INFO), NULL);
    for (int32_t visible = 0; visible < LIST_VIEW_ROWS; visible++) {
        const list_view_row_t row = {
            .icon = ICONS_COUNT,
            .name = rows[first + visible].name,
            .value = rows[first + visible].value,
        };

        list_view_draw_row(visible, &row);
    }

#if INFO_ROWS > LIST_VIEW_ROWS
    const int32_t track_height = LIST_VIEW_ROWS * LIST_VIEW_ROW_HEIGHT;
    const int32_t thumb_height = (track_height * LIST_VIEW_ROWS) / INFO_ROWS;
    const int32_t thumb_y = LIST_VIEW_TOP + (first * (track_height - thumb_height)) / MAX_SCROLL;
    draw_fill_rect(FB_WIDTH - 5, LIST_VIEW_TOP, 2, track_height, THEME_COLOUR_LINE);
    draw_fill_rect(FB_WIDTH - 5, thumb_y, 2, thumb_height, THEME_COLOUR_ACCENT);
#endif

    bars_draw_keys(NULL, text(TEXT_UI_BACK));
}

const ui_screen_t firmware_info_screen = {
    .handle = handle,
    .draw = draw,
};
