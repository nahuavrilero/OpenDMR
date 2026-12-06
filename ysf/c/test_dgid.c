#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "ysf_radio.c"
#include "codeplug_text.h"
#include "custom_data.h"
#include "flash.h"
#include "list_screen.h"
#include "number_entry.h"
#include "sound.h"
#include "ysf_destinations.h"

static uint8_t block[412];
static uint32_t block_length;
static uint8_t selected = 12;
static bool notified;
static const ui_pick_list_t *list;
static void (*manual_set)(uint8_t);
static uint8_t manual_initial;

TickType_t xTaskGetTickCount(void) { return 0; }
uint32_t systime_get_us(void) { return 0; }
void p25_ev_log(uint16_t event, uint16_t arg) { (void)event; (void)arg; }
void vocoderReset(void) {}
void vocoderDecodeFrame(const uint8_t *in, int16_t *out) { (void)in; (void)out; }
void voice_play_prepare(void) {}
void voice_play_end(void) {}
int16_t *voice_play_frame(void) { return NULL; }
void voice_play_put(void) {}
bool ui_post(const ui_event_t *event) { return event->what == UI_DATA_SIGNAL; }

uint32_t custom_data_find(uint32_t type, uint32_t *length)
{
    assert(type == CUSTOM_DATA_TYPE_YSF_ALIASES);
    *length = block_length;
    return block_length ? 1 : 0;
}

bool flash_read(uint32_t address, uint8_t *data, uint32_t length)
{
    assert(address >= 1 && address - 1 + length <= sizeof(block));
    memcpy(data, block + address - 1, length);
    return true;
}

void codeplug_text_name(const char *raw, int n, char *text, size_t size)
{
    snprintf(text, size, "%.*s", n, raw); // the fixture uses ASCII
}

const int16_t SOUND_ACK[] = {0};
const int16_t SOUND_ERROR[] = {0};
void ui_key_beep(const int16_t *melody) { assert(melody); }
const char *text(text_id_t id)
{
    return id == TEXT_ALL ? "ALL" : (id == TEXT_MANUAL ? "Manual" : "");
}
bool ui_notify(text_id_t line1, text_id_t line2, ui_notice_kind_t kind, uint32_t ms)
{
    assert(line1 == TEXT_YSF_NO_LAST_DGID && line2 == TEXT_COUNT && kind == UI_NOTICE_INFO && ms > 0);
    notified = true;
    return true;
}
const ui_screen_t pick_list_screen = {0};
void ui_push(const ui_screen_t *screen, void *arg) { assert(screen == &pick_list_screen); list = arg; }
void ui_pop(void) { list = NULL; }
void number_entry_open_dgid(uint8_t current, void (*set)(uint8_t))
{
    manual_initial = current;
    manual_set = set;
}

static void set_destination(uint8_t dgid)
{
    selected = dgid;
    ysf_radio_set_dgid(dgid);
}

static void feed(const uint8_t *frame, unsigned n)
{
    for (unsigned i = 0; i < n; i++) {
        on_dibit(NULL, frame[i]);
    }
}

static void dn_frame(unsigned dgid, uint8_t *frame)
{
    ysf_fich_t fich = {.fi = YSF_FI_CC, .ft = 6, .dt = YSF_DT_VD2, .sc = dgid};
    const uint8_t dch[10] = "**********";
    const uint8_t voice[5][9] = {{0}};
    ysf_tx_vd2(&fich, dch, voice, frame);
}

int main(void)
{
    uint8_t got = 80;
    uint8_t frame[YSF_FRAME_DIBITS];
    char label[YSF_DGID_LABEL_SIZE];

    set_destination(12);
    rx_frequency = 43345000;
    ysf_rx_init(&rx);
    ysf_reply_to_last(rx_frequency, set_destination);
    assert(notified && selected == 12 && !ysf_radio_last_dgid(rx_frequency, &got) && got == 80);

    ysf_fich_t header = {.ft = 6, .dt = YSF_DT_VD2, .sc = 10};
    ysf_tx_hc_tc(&header, YSF_FI_HC, "**********", "LU1ABC", frame);
    feed(frame, YSF_FRAME_DIBITS);
    assert(call.dgid == 10 && !ysf_radio_last_dgid(rx_frequency, &got));
    assert(!strcmp(call.src, "LU1ABC") && !strcmp(call.dst, "**********"));

    dn_frame(10, frame);
    feed(frame, YSF_FRAME_DIBITS - 1);
    assert(!ysf_radio_last_dgid(rx_frequency, &got));
    feed(frame + YSF_FRAME_DIBITS - 1, 1);
    assert(ysf_radio_last_dgid(rx_frequency, &got) && got == 10);
    assert(!ysf_radio_last_dgid(rx_frequency + 1, &got) && got == 10);

    dn_frame(11, frame);
    feed(frame, YSF_FRAME_DIBITS);
    assert(ysf_radio_last_dgid(rx_frequency, &got) && got == 11 && call.dgid == 11);
    assert(tx_dgid == 12 && selected == 12);
    ysf_reply_to_last(rx_frequency, set_destination);
    assert(selected == 11 && tx_dgid == 11);

    dn_frame(12, frame);
    memset(frame + YSF_SYNC_DIBITS, 0, 100);
    feed(frame, YSF_FRAME_DIBITS);
    assert(!rx.fich_ok && ysf_radio_last_dgid(rx_frequency, &got) && got == 11);

    dn_frame(12, frame);
    for (unsigned i = 0; i < 5; i++) {
        memset(frame + 120 + 72 * i, 0, 20);
    }
    feed(frame, YSF_FRAME_DIBITS);
    assert(rx.fich_ok && !rx.dch_ok[0] && ysf_radio_last_dgid(rx_frequency, &got) && got == 11);

    dn_frame(100, frame);
    feed(frame, YSF_FRAME_DIBITS);
    assert(ysf_radio_last_dgid(rx_frequency, &got) && got == 11);

    dn_frame(0, frame);
    feed(frame, YSF_FRAME_DIBITS);
    assert(ysf_radio_last_dgid(rx_frequency, &got) && got == 0 && tx_dgid == 11);
    header.sc = 99;
    ysf_tx_hc_tc(&header, YSF_FI_TC, "**********", "LU1ABC", frame);
    feed(frame, YSF_FRAME_DIBITS);
    assert(!call.active && ysf_radio_last_dgid(rx_frequency, &got) && got == 0);

    // Late entry: the destination in FN 0 must never become the operator's callsign.
    const uint8_t voice[5][9] = {{0}};
    ysf_fich_t late = {.fi = YSF_FI_CC, .ft = 6, .dt = YSF_DT_VD2, .sc = 12};
    ysf_tx_vd2(&late, (const uint8_t *)"K1DST     ", voice, frame);
    feed(frame, YSF_FRAME_DIBITS);
    assert(call.active && !call.src[0] && !strcmp(call.dst, "K1DST"));

    late.fn = 1;
    ysf_tx_vd2(&late, (const uint8_t *)"LU2SRC/M  ", voice, frame);
    feed(frame, YSF_FRAME_DIBITS);
    assert(!strcmp(call.src, "LU2SRC/M") && !strcmp(call.dst, "K1DST"));

    ysf_tx_vd2(&late, (const uint8_t *)"K2BAD     ", voice, frame);
    for (unsigned i = 0; i < 5; i++) {
        memset(frame + 120 + 72 * i, 0, 20);
    }
    feed(frame, YSF_FRAME_DIBITS);
    assert(!rx.dch_ok[0] && !strcmp(call.src, "LU2SRC/M"));

    ysf_aliases_init();
    ysf_dgid_label(label, sizeof(label), "RX ", 7);
    assert(strcmp(label, "RX DG-ID 07") == 0);
    block_length = sizeof(block);
    block[0] = 1;
    block[1] = 3;
    block[4] = 10;
    memcpy(block + 5, "Argentina Link", 14);
    block[21] = 11;
    memcpy(block + 22, "Argentina Room", 14);
    block[38] = 12;
    memcpy(block + 39, "Kansas City Wide", 16);
    ysf_aliases_init();
    assert(ysf_alias_count() == 3);
    ysf_dgid_label(label, sizeof(label), "TX ", 12);
    assert(strcmp(label, "TX 12 Kansas City Wide") == 0);

    ysf_destinations_open(12, set_destination);
    assert(list && list->count() == 6);
    list->name(0, label, sizeof(label));
    assert(strcmp(label, "TX 12 Kansas City Wide") == 0);
    list->name(2, label, sizeof(label));
    assert(strcmp(label, "00 ALL") == 0);
    list->pick(4);
    assert(selected == 11 && !list);
    ysf_destinations_open(selected, set_destination);
    list->pick(1);
    assert(!list && manual_initial == 11 && selected == 11);
    manual_set(99);
    assert(selected == 99);

    block[38] = 11;
    ysf_aliases_init();
    assert(ysf_alias_count() == 0);
    puts("YSF frames, DG-ID validation, reply, aliases and selector passed");
}
