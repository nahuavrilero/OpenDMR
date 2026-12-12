#ifndef DM32_HOTSPOT_TX_CHECK_H
#define DM32_HOTSPOT_TX_CHECK_H

#include "radio.h"

// Relayed YSF frames already carry the originating station's callsign. Keep every RF and band check.
static inline bool hotspot_tx_check_ok(radio_tx_check_t check, bool ysf)
{
    return check == RADIO_TX_OK || (ysf && check == RADIO_TX_NO_CALLSIGN);
}

#endif
