"""YSF relays carry their source callsign, but must still pass all RF checks."""
from testlib.cc import CProgram

TX_CHECK = CProgram('hotspot_tx_check', sources=('tests/firmware/test_hotspot_tx_check.c',),
                    includes=('src/services',))


def test_hotspot_tx_check(check_c):
    check_c(TX_CHECK)
