#include <stdio.h>
#include "list_screen.h"
#include "number_entry.h"
#include "sound.h"
#include "ysf_aliases.h"
#include "ysf_destinations.h"
#include "ysf_radio.h"

enum { CURRENT, MANUAL, FIRST_ALIAS };
static uint8_t current_dgid;
static bool show_all;
static void (*set_dgid)(uint8_t);

static int count(void)
{
    return FIRST_ALIAS + show_all + ysf_alias_count();
}

static void name(int index, char *out, size_t size)
{
    if (index == CURRENT) {
        ysf_dgid_label(out, size, "TX ", current_dgid);
    } else if (index == MANUAL) {
        snprintf(out, size, "%s 00-99", text(TEXT_MANUAL));
    } else if (show_all && index == FIRST_ALIAS) {
        snprintf(out, size, "00 %s", text(TEXT_ALL));
    } else {
        char alias[YSF_DGID_LABEL_SIZE];
        uint8_t dgid;
        if (ysf_alias_at(index - FIRST_ALIAS - show_all, &dgid, alias, sizeof(alias))) {
            snprintf(out, size, "%02u %s", (unsigned)dgid, alias);
        } else {
            out[0] = 0;
        }
    }
}

static void value(int index, char *out, size_t size)
{
    if (index == CURRENT) {
        snprintf(out, size, "RX %s", text(TEXT_ALL));
    }
}

static void pick(int index)
{
    if (index == MANUAL) {
        ui_pop();
        number_entry_open_dgid(current_dgid, set_dgid);
        return;
    }
    uint8_t dgid = current_dgid;
    if (show_all && index == FIRST_ALIAS) {
        dgid = 0;
    } else if (index != CURRENT) {
        char alias[YSF_DGID_LABEL_SIZE];
        if (!ysf_alias_at(index - FIRST_ALIAS - show_all, &dgid, alias, sizeof(alias))) {
            ui_key_beep(SOUND_ERROR);
            return;
        }
    }
    set_dgid(dgid);
    ui_key_beep(SOUND_ACK);
    ui_pop();
}

static const ui_pick_list_t destinations = {
    .title = TEXT_YSF_SELECT_DGID,
    .icon = ICONS_COUNT,
    .count = count,
    .name = name,
    .value = value,
    .pick = pick,
};

void ysf_destinations_open(uint8_t current, void (*set)(uint8_t))
{
    char name[YSF_DGID_LABEL_SIZE];
    uint8_t first;
    show_all = !ysf_alias_at(0, &first, name, sizeof(name)) || first != 0;
    current_dgid = current;
    set_dgid = set;
    ui_push(&pick_list_screen, (void *)&destinations);
}

void ysf_reply_to_last(uint32_t frequency, void (*set)(uint8_t))
{
    uint8_t dgid;
    if (ysf_radio_last_dgid(frequency, &dgid)) {
        set(dgid);
        ui_key_beep(SOUND_ACK);
    } else {
        ui_notify(TEXT_YSF_NO_LAST_DGID, TEXT_COUNT, UI_NOTICE_INFO, 1700);
    }
}
