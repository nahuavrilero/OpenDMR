#include <assert.h>
#include "hotspot_tx_check.h"

int main(void)
{
    assert(hotspot_tx_check_ok(RADIO_TX_OK, true));
    assert(hotspot_tx_check_ok(RADIO_TX_OK, false));
    assert(hotspot_tx_check_ok(RADIO_TX_NO_CALLSIGN, true));
    assert(!hotspot_tx_check_ok(RADIO_TX_NO_CALLSIGN, false));
    assert(!hotspot_tx_check_ok(RADIO_TX_NO_CHANNEL, true));
    assert(!hotspot_tx_check_ok(RADIO_TX_RX_ONLY, true));
    assert(!hotspot_tx_check_ok(RADIO_TX_RX_MODE, true));
    assert(!hotspot_tx_check_ok(RADIO_TX_OUT_OF_BAND, true));
    assert(!hotspot_tx_check_ok(RADIO_TX_RF_NO_LOCK, true));
    return 0;
}
