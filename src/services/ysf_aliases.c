#include <stdio.h>
#include "codeplug.h"
#include "codeplug_text.h"
#include "custom_data.h"
#include "flash.h"
#include "ysf_aliases.h"

#define ALIAS_VERSION 1
#define ALIAS_CAPACITY 24
#define ALIAS_NAME_SIZE 16
#define ALIAS_HEADER_SIZE 4
#define ALIAS_RECORD_SIZE (1 + ALIAS_NAME_SIZE)
#define ALIAS_BLOCK_SIZE (ALIAS_HEADER_SIZE + ALIAS_CAPACITY * ALIAS_RECORD_SIZE)
#define ALIAS_TEXT_SIZE ((ALIAS_NAME_SIZE / 2) * 3 + 1)

static uint32_t entries;
static uint8_t count;

void ysf_aliases_init(void)
{
    uint32_t length;
    uint32_t base = custom_data_find(CUSTOM_DATA_TYPE_YSF_ALIASES, &length);
    uint8_t header[ALIAS_HEADER_SIZE];
    int previous = -1;

    count = 0;
    if (!base || length != ALIAS_BLOCK_SIZE || !flash_read(base, header, sizeof(header)) ||
        header[0] != ALIAS_VERSION || header[1] > ALIAS_CAPACITY) {
        return;
    }
    base += ALIAS_HEADER_SIZE;
    for (uint8_t i = 0; i < header[1]; i++) {
        uint8_t prefix[2];
        if (!flash_read(base + i * ALIAS_RECORD_SIZE, prefix, sizeof(prefix)) ||
            prefix[0] > CODEPLUG_YSF_DGID_MAX || prefix[0] <= previous || !prefix[1] || prefix[1] == 0xFF) {
            return;
        }
        previous = prefix[0];
    }
    entries = base;
    count = header[1];
}

int ysf_alias_count(void)
{
    return count;
}

bool ysf_alias_at(int index, uint8_t *dgid, char *name, size_t size)
{
    uint8_t record[ALIAS_RECORD_SIZE];

    if (index < 0 || index >= count ||
        !flash_read(entries + index * ALIAS_RECORD_SIZE, record, sizeof(record))) {
        return false;
    }
    *dgid = record[0];
    codeplug_text_name((const char *)(record + 1), ALIAS_NAME_SIZE, name, size);
    return true;
}

void ysf_dgid_label(char *out, size_t size, const char *direction, uint8_t dgid)
{
    char name[ALIAS_TEXT_SIZE];
    int lo = 0;
    int hi = count;

    while (lo < hi) {
        int middle = (lo + hi) / 2;
        uint8_t candidate;
        if (!ysf_alias_at(middle, &candidate, name, sizeof(name))) {
            break;
        }
        if (candidate == dgid && name[0]) {
            snprintf(out, size, "%s%02u %s", direction, (unsigned)dgid, name);
            return;
        }
        if (candidate < dgid) {
            lo = middle + 1;
        } else {
            hi = middle;
        }
    }
    if (dgid <= CODEPLUG_YSF_DGID_MAX) {
        snprintf(out, size, "%sDG-ID %02u", direction, (unsigned)dgid);
    } else {
        snprintf(out, size, "%sDG-ID --", direction);
    }
}
