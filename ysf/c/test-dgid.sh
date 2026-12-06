#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.."
vocoder=${VOCODER_DIR:-vocoder}/c/ambe
p25=${P25_DIR:-p25}/c
test_dir=$(mktemp -d)
trap 'rm -rf -- "$test_dir"' EXIT
cat > "$test_dir/FreeRTOS.h" <<'STUB'
#include <stdint.h>
typedef uint32_t TickType_t;
#define pdMS_TO_TICKS(ms) (ms)
STUB
cat > "$test_dir/task.h" <<'STUB'
#include "FreeRTOS.h"
TickType_t xTaskGetTickCount(void);
void vTaskDelay(TickType_t ticks);
#define taskENTER_CRITICAL() ((void)0)
#define taskEXIT_CRITICAL() ((void)0)
STUB
cc -std=gnu11 -O2 -ffunction-sections -fdata-sections -I"$test_dir" \
    -Isrc/services -Isrc/hal -Isrc/config -Isrc/drivers -Isrc/dmr -Isrc/app -Isrc/ui -Isrc/ui/text -Isrc/graphics \
    -I"$vocoder" -I"$p25/p25" -I"$p25/imbe" \
    ysf/c/test_dgid.c src/services/{ysf_aliases,ysf_core,crc}.c src/app/ysf_destinations.c \
    "$vocoder"/{ambe_frame,ambe_tables}.c "$p25"/{p25/p25_fec,imbe/imbe_frame}.c \
    -Wl,--gc-sections -o "$test_dir/test-dgid"
"$test_dir/test-dgid"
