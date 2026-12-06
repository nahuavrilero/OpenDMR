#!/usr/bin/env python3
"""Exercise the firmware's ODID and callsign lookups on the host, with mock flash."""

import argparse
import ctypes as c
from itertools import product
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from id_db import HEADER_AT, WINDOW_SIZE, Reader, build, load

SRC = Path(__file__).resolve().parents[2] / 'src'

# Export only the code under test so the cable, codeplug and settings are not needed on the host.
MOCK = r'''
#include <string.h>
#include "flash.h"
#include "dmr_ids.h"
#include "amateur_callsign.h"

static const uint8_t *window;
static uint32_t reads;

bool flash_read(uint32_t address, uint8_t *out, uint32_t size)
{
    if (address > FLASH_WINDOW_SIZE || size > FLASH_WINDOW_SIZE - address) {
        return false;
    }
    memcpy(out, window + address, size);
    reads++;
    return true;
}

#define EXPORT __attribute__((visibility("default")))
EXPORT void install(const uint8_t *flash) { window = flash; dmr_ids_init(); }
EXPORT uint32_t read_count(void) { return reads; }
EXPORT bool by_call(const char *call, dmr_ids_info_t *info) { return dmr_ids_info_callsign(call, info); }
EXPORT bool by_id(uint32_t id, dmr_ids_info_t *info) { return dmr_ids_info(id, info); }
EXPORT bool label_by_id(uint32_t id, char *text, size_t size) { return dmr_ids_lookup(id, text, size); }
EXPORT const char *entity(const char *call) { return amateur_callsign_entity(call); }
'''


class Info(c.Structure):
    _fields_ = [('call', c.c_char * 16)] + [(f, c.c_char * 64) for f in ('name', 'city', 'state', 'country')]

    def fields(self):
        return tuple(getattr(self, field).decode() for field, _ in self._fields_)


class Radio:
    def __init__(self, directory):
        mock = directory / 'mock.c'
        mock.write_text(MOCK)
        library = directory / 'libcallsign.so'
        subprocess.run([
            'cc', '-std=c11', '-O2', '-fPIC', '-fvisibility=hidden', '-shared', '-ffunction-sections', '-fdata-sections',
            *('-I' + str(SRC / d) for d in ('services', 'drivers', 'hal', 'config')),
            str(mock), *(str(SRC / 'services' / (m + '.c')) for m in ('dmr_ids', 'amateur_callsign')),
            '-Wl,--gc-sections,-z,defs', '-o', str(library),
        ], check=True)
        self.api = c.CDLL(str(library))
        self.api.install.argtypes = [c.c_char_p]
        self.api.install.restype = None
        self.api.read_count.restype = c.c_uint32
        self.api.by_call.argtypes = [c.c_char_p, c.POINTER(Info)]
        self.api.by_call.restype = c.c_bool
        self.api.by_id.argtypes = [c.c_uint32, c.POINTER(Info)]
        self.api.by_id.restype = c.c_bool
        self.api.label_by_id.argtypes = [c.c_uint32, c.c_char_p, c.c_size_t]
        self.api.label_by_id.restype = c.c_bool
        self.api.entity.argtypes = [c.c_char_p]
        self.api.entity.restype = c.c_char_p

    def install(self, db=None, legacy=False):
        window = bytearray(b'\xff' * WINDOW_SIZE)
        if db:
            base, body, header, _ = db
            window[base:HEADER_AT] = body
            window[HEADER_AT:] = header
        if legacy:
            label = b'LU1TST Legacy'
            struct.pack_into('<2scBII', window, 0x50000, b'Id', b'\0', 0x4a + 4 + len(label), 0, 1)
            struct.pack_into('<I', window, 0x5000c, 0x07220001)
            window[0x50010:0x50010 + len(label)] = label
        self.window = bytes(window)
        self.api.install(self.window)

    def by_call(self, call):
        info = Info()
        if self.api.by_call(call.encode(), c.byref(info)):
            return info.fields()
        assert info.fields() == ('',) * 5
        return None

    def by_id(self, number):
        info = Info()
        return info.fields() if self.api.by_id(number, c.byref(info)) else None

    def label_by_id(self, number):
        text = c.create_string_buffer(96)
        return text.value.decode() if self.api.label_by_id(number, text, len(text)) else None


def collision():
    hashes = {}
    for letters in product('ABCDEFGHIJKLMNOPQRSTUVWXYZ', repeat=3):
        call = 'LU9' + ''.join(letters)
        h = 2166136261
        for ch in call:
            h = ((h ^ ord(ch)) * 16777619) & 0xffffffff
        group = hashes.setdefault((h & 15, h >> 24), [])
        group.append(call)
        if len(group) == 3:
            return group
    raise AssertionError('missing fixture collision')


def check_fixtures(radio):
    collide1, collide2, collide_miss = collision()
    rows = [
        (3100001, 'K1TST', 'Taylor', 'Boston', 'Massachusetts', 'United States'),
        (7220001, 'LU1TST', 'Ana', '', '', 'Argentina'),
        (7220002, 'LU1TST', 'Alicia', 'Cordoba', 'Cordoba', 'Argentina'),
        (7220003, 'LU1TST', 'Alicia2', 'Cordoba', 'Cordoba', 'Argentina'),
        (7220004, 'LU1TST/P', 'Portable', 'Rosario', 'Santa Fe', 'Argentina'),
        (7220005, collide1, 'First', '', '', 'Argentina'),
        (7220006, collide2, 'Second', '', '', 'Argentina'),
    ]
    db = build(rows)
    radio.install(db)
    assert radio.by_call(' lu1tst  ') == rows[2][1:]
    assert radio.by_call('LU1TST/P') == rows[4][1:]
    assert radio.by_call('LU1TST/M') == rows[2][1:]
    assert radio.by_call('K1TST') == rows[0][1:]
    assert radio.by_call('DL1ZZZ') is None
    assert radio.by_call('LU1 TST') is None
    assert radio.by_call('LU1TST//M') is None
    assert radio.by_call(collide1) == rows[5][1:]
    assert radio.by_call(collide2) == rows[6][1:]
    assert radio.by_call(collide_miss) is None
    assert radio.by_call('LU1TST') == rows[2][1:]
    assert radio.by_id(7220003) == rows[3][1:]
    assert radio.label_by_id(7220001) == 'LU1TST Ana'
    assert radio.by_id(310000199) == rows[0][1:]  # a DMR ID with a hotspot ESSID

    radio.install(build(rows[1:]))
    assert radio.by_call('LU1TST') == rows[2][1:]
    assert radio.by_call('K1TST') is None

    radio.install(build(rows, indexed=False))
    assert radio.by_call('LU1TST') is None
    assert radio.by_id(7220002) == rows[2][1:]

    base, body, header, stats = db
    bad_index = bytearray(body)
    at, = struct.unpack_from('<I', header, 28)
    struct.pack_into('<I', bad_index, at + 4, 0xffffffff)  # invalid count
    radio.install((base, bad_index, header, stats))
    assert radio.by_call('LU1TST') is None
    assert radio.by_id(7220002) == rows[2][1:]

    bad_header = bytearray(header)
    bad_header[4] = 9
    radio.install((base, body, bad_header, stats), legacy=True)
    assert radio.by_call('LU1TST') is None
    assert radio.label_by_id(7220001) == 'LU1TST Legacy'
    radio.install()
    assert radio.by_call('LU1TST') is None
    assert radio.by_id(7220001) is None

    for call, expected in [(b' lu1tst/p  ', b'Argentina'), (b'K1TST', b'United States'), (b'EA8TST', b'Canary Islands'),
                           (b'EA1TST', b'Spain'), (b'G1TST', b'United Kingdom'), (b'KG4TST', None),
                           (b'EA8/LU1TST', None), (b'JD1TST', None), (b'ALL', None), (b'ZZZZ', None)]:
        assert radio.api.entity(call) == expected, call
    print('Firmware callsign hits, suffixes, duplicates, collisions, filters, legacy DMR and country fallback passed')


def check_csv(radio, path):
    rng = random.Random(14)
    result = {}
    for scope, selected, prefix in [('international', None, '310'), ('Argentina', 'Argentina Republic', '722')]:
        rows = load(path, selected)
        db = build(rows)
        radio.install(db)
        _, body, header, _ = db
        reference = Reader(header + body)
        for row in rng.sample(rows, min(600, len(rows))):
            assert radio.by_id(row[0]) == reference.lookup(row[0])[1:]
        shown = [r for r in rows if r[5] == ('United States' if selected is None else selected)
                 and str(r[0]).startswith(prefix) and r[1].isascii() and r[1].isalnum() and len(r[1]) <= 10]
        assert shown, f'no matching records in the {scope} input'
        queries = rng.sample(shown, min(600, len(shown)))
        start = radio.api.read_count()
        for row in queries:
            found = radio.by_call(row[1])
            assert found and found[0] == row[1]
        reads = radio.api.read_count() - start
        result[scope] = (len(queries), reads)
    for scope, (n, reads) in result.items():
        print(f'{scope}: {n} RadioID callsigns found, {reads / n:.1f} mock flash reads per lookup; 600 DMR IDs compared')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--csv', help='also test a local international RadioID CSV')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        radio = Radio(Path(temp))
        check_fixtures(radio)
        if args.csv:
            check_csv(radio, args.csv)
