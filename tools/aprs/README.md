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

**Messages → APRS** keeps one packet per source callsign and SSID, with the ten most recent stations first.
A new packet from the same station updates the text and timestamp. The oldest station is replaced when the list
is full. The list is kept in RAM and clears at power-off.

The two views render UTF-8 and recover Latin-1 and Windows-1252 characters in recognized text fields. Curly
quotes and long dashes are shown with plain equivalents. The raw information field is preserved for debugging.

If the burst is audible but the row does not update, check that the receiver is on a configured FM memory
in single watch and that the transmitter is sending 1200-baud AFSK to that frequency. The decoder checks the
AX.25 FCS, UI control/PID and source, destination and digipeater addresses. On OpenDMR the source callsign
comes from **CPS → General → Identity → Callsign** and the SSID is set in the APRS profile.

Run `python3 tools/aprs/test_firmware_rx.py` on Linux with a C compiler. It exercises the 8 kHz decoder, text
formatting, and history behavior. The receiver test resamples the example WAV and feeds chunks like the radio.

For hardware debugging, read `aprs_rx_debug` as seven 32-bit words using the exact ELF that was flashed.
The words are recording starts, start failures, halves read, halves missed, peak processing time in µs,
latest sample block's peak-to-peak amplitude, and packets decoded. Two words in `aprs_demod_debug`
count HDLC flags and frames rejected by their FCS across the timing candidates. The Linux build's
`toolchain/csky-elf/bin/csky-elf-nm` can resolve these symbols to addresses for the `dm32dbg.py mr` command.
Read four bytes at the address of `aprs_rx_last_packet` to get the little-endian pointer to the latest
history entry. A zero pointer means nothing was received yet. Read the information length as a little-endian
16-bit value at offset 16 from that entry, then the untouched information bytes from offset 18.
