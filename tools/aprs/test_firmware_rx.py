#!/usr/bin/env python3
"""Exercise the firmware's streaming APRS decoder on the PC."""

import ctypes as C
import math
from pathlib import Path
import struct
import subprocess
import tempfile
import wave

HERE = Path(__file__).resolve().parent
SERVICES = HERE.parents[1] / 'src/services'
SRC = SERVICES.parent
RATE = 8000
FLAG = [0, 1, 1, 1, 1, 1, 1, 0]
MIC_E_HEADER = b'`abc123R/'


def address(call, ssid=0, last=False):
    return bytes(ord(char) << 1 for char in call.ljust(6)) + bytes([0x60 | ssid << 1 | last])


def frame_bits(payload, corrupted=False, control=3, destination='APRS'):
    frame = address(destination) + address('K4DEMO', 12)
    frame += address('WIDE1', 1) * 7 + address('WIDE2', 2, True)
    frame += bytes([control, 240]) + payload
    crc = 0xffff
    for byte in frame:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x8408 if crc & 1 else 0)
    frame += struct.pack('<H', (crc ^ 0xffff) ^ int(corrupted))
    bits = FLAG * 24
    ones = 0
    for byte in frame:
        for i in range(8):
            bit = (byte >> i) & 1
            bits.append(bit)
            ones = ones + 1 if bit else 0
            if ones == 5:
                bits.append(0)
                ones = 0
    return bits + FLAG * 5


def modulate(bits, offset=0, baud=1200, lowpass=0):
    samples = [6000] * offset
    phase = 0
    clock = 0
    tone = 0
    sample = 0
    for bit in bits:
        tone ^= 1 - bit
        while clock < RATE:
            phase += math.tau * (2200 if tone else 1200) / RATE
            sample = lowpass * sample + (1 - lowpass) * 10000 * math.sin(phase)
            samples.append(round(sample + 6000))
            clock += baud
        clock -= RATE
    return samples


def fixture_at_8k(path):
    with wave.open(str(path), 'rb') as wav:
        assert (wav.getnchannels(), wav.getsampwidth()) == (1, 2)
        rate = wav.getframerate()
        audio = wav.readframes(wav.getnframes())
    pcm = struct.unpack(f'<{len(audio) // 2}h', audio)
    out = []
    for time in range(0, (len(pcm) - 1) * RATE, rate):
        i, frac = divmod(time, RATE)
        out.append((pcm[i] * (RATE - frac) + pcm[i + 1] * frac) // RATE)
    return out


def base91(value):
    encoded = bytearray(4)
    for i in range(3, -1, -1):
        value, remainder = divmod(value, 91)
        encoded[i] = remainder + 33
    return bytes(encoded)


def test_format(decoder):
    decoder.aprs_rx_format.argtypes = [C.c_char_p, C.c_char_p, C.POINTER(C.c_uint8), C.c_uint]
    decoder.aprs_rx_format.restype = None

    def format_line(data):
        output = C.create_string_buffer(268)
        decoder.aprs_rx_format(output, b'S57LN', (C.c_uint8 * len(data))(*data), len(data))
        return output.value.decode()

    comment = 'Ciudad: Córdoba, radio@example.org'
    plain = b'=4603.63N/01431.26E>123/045' + comment.encode()
    assert format_line(plain) == f'S57LN: {comment} | 4603.63N 01431.26E'
    compressed = b'/' + base91(380926 * 50) + base91(190463 * 105) + b'>  !'
    assert format_line(b'@301957z' + compressed + comment.encode()) == f'S57LN: {comment} | 40.0000N 75.0000W'
    assert format_line(b'!' + compressed) == 'S57LN: 40.0000N 75.0000W'
    mic_e_cases = [
        (b'', 'Mic-E'),
        (b'Plain text (8', 'Plain text (8'),
        (b'>Alta Gracia^', 'Alta Gracia'),
        (b']"4T}C\xf3rdoba=', 'Córdoba | Alt. 61 m'),
        (b'\x60"4T}C\xf3rdoba_3', 'Córdoba | Alt. 61 m'),
        (b'\x60Pe\xf1\xf3n_ \r\n', 'Peñón'),
        (b"'Alta Gracia(8", 'Alta Gracia'),
        (b"'Alta Gracia|4", 'Alta Gracia'),
        (b"\x60C\xf3rdoba_z", 'Córdoba_z'),  # Unrecognized suffix stays with the comment.
        (b' ' + base91(9980)[1:] + b'}', 'Alt. -20 m'),
        (b'"4T}', 'Alt. 61 m'),
        (b']"4T', '"4T'),  # A truncated altitude field stays as text.
        (b']"4 }Comentario', '"4 }Comentario'),
        (b"\x60ABcd", 'Mic-E'),
        (b"'7200007100", 'Mic-E'),
        (b"\x1d\x00\x80\xff\x01\x0a", 'Mic-E'),
        (b'\x1d\x00', 'Mic-E'),
        (b'>', 'Mic-E'),
        (b'\r\n', 'Mic-E'),
    ]
    for status, expected in mic_e_cases:
        assert format_line(MIC_E_HEADER + status) == f'S57LN: {expected}', status
    assert format_line(b"'" + MIC_E_HEADER[1:] + b']Alta Gracia=') == 'S57LN: Alta Gracia'
    assert format_line(b':LU1ABC   :mensaje{02') == 'S57LN>LU1ABC: mensaje{02'
    assert format_line(b'>301957zBuen dia') == 'S57LN: Buen dia'
    assert format_line(b'!BAD/XYZ') == 'S57LN: !BAD/XYZ'
    assert format_line(b'!!raw\xff') == 'S57LN: !!raw?'
    accented = '¡Córdoba, Peñón y pingüinos a 20 °C!'
    for encoding in ('utf-8', 'latin-1', 'cp1252'):
        assert format_line(b'>' + accented.encode(encoding)) == f'S57LN: {accented}'
    assert format_line(':LU1ABC   :¿Dónde está?'.encode('latin-1')) == 'S57LN>LU1ABC: ¿Dónde está?'
    assert format_line(b'!4603.63N/01431.26E>' + 'Peñón'.encode('latin-1')) == 'S57LN: Peñón | 4603.63N 01431.26E'
    typographic = '“Señal” — 20\u00a0°C… ’ € • Œ'
    for encoding in ('utf-8', 'cp1252'):
        assert format_line(b'>' + typographic.encode(encoding)) == 'S57LN: "Señal" - 20 °C... \' EUR * Œ'
    assert format_line(b'>Co\xcc\x81rdoba, Nin\xcc\x83o, Pingu\xcc\x88ino') == 'S57LN: Córdoba, Niño, Pingüino'
    assert format_line('>Città · Žilina · 東京 · 📡'.encode()) == 'S57LN: Città · Žilina · 東京 · 📡'
    assert format_line(b'>L\x00R\r\nX\x81') == 'S57LN: L?R  X?'
    assert format_line(b'>C\xc3\xb3rdoba y Pe\xf1a') == 'S57LN: Córdoba y Peña'
    # Truncated, overlong, surrogate and out-of-range UTF-8 cannot leak invalid output.
    for malformed in (b'\xe2\x82', b'\xc0\xaf', b'\xed\xa0\x80', b'\xf4\x90\x80\x80'):
        assert format_line(b'!!' + malformed) == 'S57LN: !!' + '?' * len(malformed)
        assert format_line(b'>' + malformed).startswith('S57LN: ')
    long_line = format_line(b':LU1ABC   :' + ('á' * 122).encode())
    assert long_line.endswith('á') and len(long_line.encode()) <= 267
    # The legacy text may grow when encoded for display. Keep the last glyph whole.
    assert format_line(b'>' + b'\xe1' * 255) == 'S57LN: ' + 'á' * 130
    assert format_line(b':LU1ABC   :' + b'\xe1' * 122 + b'A' * 8 + b'\x85') == 'S57LN>LU1ABC: ' + 'á' * 122 + 'A' * 8


def test_history(temp):
    # The history runs unchanged with the radio's hardware dependencies replaced on the host.
    (temp / 'FreeRTOS.h').touch()
    (temp / 'task.h').write_text('#define taskENTER_CRITICAL() ((void)0)\n#define taskEXIT_CRITICAL() ((void)0)\n')
    program = temp / 'aprs-history'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2', '-I', str(temp),
                    '-I', str(SERVICES), '-I', str(SRC / 'dmr'), '-I', str(SRC / 'ui'), '-I', str(SRC / 'ui/text'),
                    str(SERVICES / 'aprs_rx.c'), str(SERVICES / 'aprs_format.c'), str(HERE / 'test_history.c'),
                    '-o', str(program)], check=True)
    subprocess.run([program], check=True)


def main():
    with tempfile.TemporaryDirectory() as temp:
        lib_path = Path(temp) / 'aprs_demod.so'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2', '-shared', '-fPIC',
                        str(SERVICES / 'aprs_demod.c'), str(SERVICES / 'aprs_format.c'), str(SERVICES / 'crc.c'),
                        '-o', str(lib_path)], check=True)
        decoder = C.CDLL(str(lib_path))
        callback_type = C.CFUNCTYPE(None, C.c_char_p, C.POINTER(C.c_uint8), C.c_uint)
        decoder.aprs_demod_reset.restype = None
        decoder.aprs_demod_feed.argtypes = [C.POINTER(C.c_int16), C.c_uint, callback_type]
        decoder.aprs_demod_feed.restype = None

        def decode(samples, reset_at=None):
            packets = []
            callback = callback_type(lambda call, p, n: packets.append((call, C.string_at(p, n))))
            decoder.aprs_demod_reset()
            for start in range(0, len(samples), 128):
                if start == reset_at:
                    decoder.aprs_demod_reset()
                chunk = samples[start:start + 128]
                decoder.aprs_demod_feed((C.c_int16 * len(chunk))(*chunk), len(chunk), callback)
            return packets

        assert decode(fixture_at_8k(HERE / 'examples/afsk-1200.wav')) == [
            (b'S57LN', b'=4603.63N/01431.26E-Op. Andrej')]
        payload = (b':LU1ABC   : ' + b'abcdefghijklmnopqrstuvwxyz ' * 10)[:256]
        bits = frame_bits(payload)
        expected = [(b'K4DEMO-12', payload)]
        for phase in range(7):
            for baud in (1199.8, 1200, 1200.2):
                packets = decode(modulate(bits, phase, baud, lowpass=0.812))
                assert packets == expected, (phase, baud, packets)
        assert decode(modulate(bits + bits)) == expected * 2
        assert not decode(modulate(frame_bits(payload, corrupted=True)))
        assert not decode(modulate(frame_bits(payload, control=0)))
        assert not decode(modulate(bits), reset_at=8192)
        mic_e = MIC_E_HEADER + b'\x60"4T}C\xf3rdoba_3'
        assert decode(modulate(frame_bits(mic_e, destination='ABCDEF'))) == [(b'K4DEMO-12', mic_e)]
        test_format(decoder)
        test_history(Path(temp))
        print('Valid WAV and maximum-length APRS frames decoded. Invalid and interrupted frames rejected.')
        print('Position, Mic-E, message and status formatted. UTF-8, Latin-1, Windows-1252 and truncation checked.')
        print('APRS history deduplication, SSIDs, eviction and channel selection checked.')


if __name__ == '__main__':
    main()
