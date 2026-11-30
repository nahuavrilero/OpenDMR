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
