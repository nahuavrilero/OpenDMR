"""Only the complete, explicit MMVDM shutdown command ends the hotspot."""
from testlib.cc import CProgram

EXIT = CProgram('hotspot_exit', sources=('tests/firmware/test_hotspot_exit.c',),
                includes=('src/services',))


def test_hotspot_exit(check_c):
    check_c(EXIT)
