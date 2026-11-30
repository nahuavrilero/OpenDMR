# APRS receiver for PC

This prototype reads a mono 16-bit PCM WAV file at 8–48 kHz and prints
Bell 202 (1200/2200 Hz, 1200 baud) AX.25 UI packets. It decodes NRZI and
HDLC bit stuffing, checks the AX.25 FCS and prints the source, destination,
path and payload. It accepts a capture file and runs entirely offline.

From the repository root:

```sh
cc -std=c11 -O2 -Wall -Wextra -Wpedantic tools/aprs/aprs_rx.c -lm -o /tmp/opendmr-aprs-rx
/tmp/opendmr-aprs-rx tools/aprs/examples/afsk-1200.wav
```

Expected packet:

```text
S57LN>APRS:=4603.63N/01431.26E-Op. Andrej
```

Exit status is 0 for at least one valid UI packet, 1 for no valid packets,
and 2 for input or usage errors. The first implementation tries multiple
fixed symbol phases. Sample-clock drift and noisy captures still need
characterization. The program does not use a radio interface.

## Example audio

[afsk-1200.wav](examples/afsk-1200.wav) is the original 44.1 kHz fixture
from [Ashen Chathuranga's aprs-rx repository](https://github.com/ktauchathuranga/aprs-rx/blob/a4c1963fa022d90e2aaf7690931c43889f1f0c83/AFSK_1200_baud.wav),
redistributed with its [MIT license](examples/LICENSE-MIT.txt).

To check the result independently, run
`atest tools/aprs/examples/afsk-1200.wav` with Dire Wolf.

## DM-32UV receiver

On an FM memory channel, assign an APRS configuration and use single watch. The tone and squelch
row displays the source callsign and text of the latest valid 1200-baud AX.25 UI packet. Positions
show the comment before the coordinates. Mic-E reports show their status text. Longer
payloads cycle through the row. The receive path stays awake on this channel.

Run `python3 tools/aprs/test_firmware_rx.py` to exercise the radio's 8 kHz decoder on a Linux PC with
a C compiler. The test resamples the example WAV and feeds the decoder in chunks like the radio.

For hardware debugging, read `aprs_rx_debug` as seven 32-bit words using the exact ELF that was flashed.
The words are recording starts, start failures, halves read, halves missed, peak processing time in µs,
latest sample block's peak-to-peak amplitude, and packets decoded. Two words in `aprs_demod_debug`
count HDLC flags and frames rejected by their FCS across the timing candidates. The Linux build's
`toolchain/csky-elf/bin/csky-elf-nm` can resolve these symbols to addresses for the `dm32dbg.py mr` command.
The `aprs_rx_last_packet` symbol keeps the raw information length (little-endian 16-bit at offset 12)
and the untouched information bytes (offset 24) for inspecting unexpected payloads.
