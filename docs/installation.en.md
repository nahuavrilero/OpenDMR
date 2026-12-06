# OpenDMR · Nahü installation guide

Install OpenDMR on a Baofeng DM-32 or DM-32UV, update an existing installation, or restore the stock firmware.
Both the standard build and the build without P25 were tested on the DM-32UV hardware revision 6.

[User manual](manual.en.md) · [Guía del fork en español](fork.es.md) · [中文安装指南](installation.md)

> Flashing can leave the radio unable to start. Before replacing the stock firmware, save and verify backups of
> both flash chips. The data flash contains the factory transmit and receive calibration measured for your radio.

## Contents

1. [What you need](#1-what-you-need)
2. [Backup (required)](#2-backup-required)
3. [Writing the firmware](#3-writing-the-firmware)
4. [First start](#4-first-start)
5. [Writing the codeplug](#5-writing-the-codeplug)
6. [Updating](#6-updating)
7. [Going back to the stock firmware](#7-going-back-to-the-stock-firmware)
8. [Troubleshooting](#8-troubleshooting)

## 1. What you need

### The release

Download the ZIP from the [fork's Releases page](https://github.com/nahuavrilero/OpenDMR/releases) and extract
it with its folder structure intact. Run commands from the extracted folder that contains `opendmr.bin` and `tools/`.

| File | Purpose |
| --- | --- |
| `opendmr.bin` | Raw firmware for CPS Flasher, `fw_update.py`, and `dm32_dump.py`. Use it for the procedures below. |
| `opendmr_BFUV32.bin` | OpenDMR wrapped for the Baofeng Firmware Loader in stock update mode (hold PTT + SK1 while powering on). |
| `opendmr-cps.html` | Packaged **OpenDMR CPS · Nahü**. Open it in desktop Chrome or Edge. |
| `tools/backup/dm32_dump.py`, `tools/backup/dumper/dumper.bin` | Read or write either flash chip through the CPU bootloader. |
| `tools/debug/fw_update.py`, `tools/debug/updater/updater.bin` | Update a radio that is running OpenDMR. |
| `tools/debug/pin_wipe.py`, `tools/ids/id_db.py` | Clear a forgotten PIN or load a DMR ID database with places. See the [manual](manual.en.md). |
| `docs/`, `VERSION.txt` | Guides and build details, including the firmware commit and CPS version. |

If you downloaded `SHA256SUMS.txt`, compare the ZIP's SHA-256 hash with its entry. On Windows use
`Get-FileHash -Algorithm SHA256 OpenDMR-<version>.zip` and on Linux use `sha256sum OpenDMR-<version>.zip`,
substituting the actual filename.

If you build from source on Linux, `bash tools/build-linux.sh` builds the standard firmware, and
`P25=0 bash tools/build-linux.sh` writes the variant without P25 to a separate directory with `-nop25` in its name.
Use the `opendmr.bin` inside the chosen build directory. The build script prints the output path.
`bash tools/build-cps.sh` generates `~/Work/OpenDMR-build/builds/opendmr-cps-nahu.html` by default. See the [Linux build prerequisites](fork.es.md#compilar-en-linux).

### Cable and software

Charge the battery and seat the programming plug all the way into the radio. On Windows, find the port under
**Device Manager → Ports (COM & LPT)**. On Linux, check which device appears when you connect the cable and
make sure your account can access it. The examples use `COM6` and `/dev/ttyUSB0`. Substitute your actual port.
Only one application can use it at a time.

For the browser workflow, open the CPS in desktop Chrome or Edge with Web Serial. Click **Connect**, select the
port, open **Flasher**, then click **Choose folder…** and select the extracted release folder. If you built the
firmware separately, you can select that build's `opendmr.bin` under **Advanced → Use another firmware file…**
after loading a release folder with the radio-side tools.

For the terminal workflow, install Python 3 and pyserial. Pillow is optional and adds progress text on the radio
during backup and restore.

**Windows (PowerShell)**

```powershell
py -m pip install pyserial pillow
```

**Linux**

```bash
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install pyserial pillow
```

Keep the virtual environment active for the Linux examples. Close or disconnect the CPS before using a terminal
command on the serial port.

## 2. Backup (required)

The **program flash** (1 or 2 MB) contains the firmware and bootloader. The **data flash** (16 MB) contains the
stock codeplug, fonts, voice prompts and the factory calibration. An exported CPS codeplug is useful as a reference
for channels. The flash backups are what you need to restore both the stock firmware and its data.

### With CPS Flasher

Open **Flasher → Backup and restore**. Download both **Program flash** and **Data flash**. For each operation,
follow the prompt to switch the radio off, then on within 30 seconds without holding any keys. Flasher detects
the chip size and verifies the reads before downloading them. Keep both files and label them with the radio's
serial number. For a 2 MB program flash backup, use the terminal when [restoring it](#7-going-back-to-the-stock-firmware).

### With the terminal

Before each `dm32_dump.py` command, switch the radio **off**. Run the command and wait for
`switch the radio on now (within 30 s)`. Switch it on within that window without holding any keys. A black screen
or a progress display with the LED off is normal. Wait for the command to finish before switching it off again.

**Windows (PowerShell)**

```powershell
New-Item -ItemType Directory -Force backup
py -u tools/backup/dm32_dump.py COM6 program backup/program-1.bin
py -u tools/backup/dm32_dump.py COM6 program backup/program-2.bin
py -u tools/backup/dm32_dump.py COM6 data backup/data-1.bin
py -u tools/backup/dm32_dump.py COM6 data backup/data-2.bin
fc.exe /b backup/program-1.bin backup/program-2.bin
fc.exe /b backup/data-1.bin backup/data-2.bin
```

**Linux**

```bash
mkdir -p backup
python3 -u tools/backup/dm32_dump.py /dev/ttyUSB0 program backup/program-1.bin
python3 -u tools/backup/dm32_dump.py /dev/ttyUSB0 program backup/program-2.bin
python3 -u tools/backup/dm32_dump.py /dev/ttyUSB0 data backup/data-1.bin
python3 -u tools/backup/dm32_dump.py /dev/ttyUSB0 data backup/data-2.bin
cmp backup/program-1.bin backup/program-2.bin
cmp backup/data-1.bin backup/data-2.bin
```

Both pairs must match byte for byte. `fc.exe` reports no differences and `cmp` exits successfully with no output
when the files match. Repeat any mismatched reads before proceeding. Keep the verified copies somewhere safe
and label them with the radio's serial number. The backups belong to that radio.

## 3. Writing the firmware

After saving both backups, choose **Flasher → Install on a stock radio → Install**. Follow the off/on prompt
without holding any keys. Keep the cable connected until Flasher confirms completion.

For the terminal alternative, use the off/on procedure from [Backup](#2-backup-required).

**Windows (PowerShell)**

```powershell
py -u tools/backup/dm32_dump.py COM6 program opendmr.bin --write --start 0xC000
```

**Linux**

```bash
python3 -u tools/backup/dm32_dump.py /dev/ttyUSB0 program opendmr.bin --write --start 0xC000
```

The command writes the firmware from `0xC000` and preserves the bootloader below that address.
It writes and verifies the sectors that differ. Once verification finishes, switch the radio off.

## 4. First start

Power on normally. OpenDMR starts on the channel screen. On a first install, set up channels and zones using
the CPS. Hold the menu key to open the main menu. Set a DMR ID in **Options → General options → User DMR ID**
or in the CPS. Set the clock under **Radio info → Time / Date**, or let the GPS set it once it has a position fix.

## 5. Writing the codeplug

1. Open **OpenDMR CPS · Nahü** in Chrome or Edge and power on the radio normally with OpenDMR running.
   Unlock it and leave it on the channel screen.
2. Click **Connect** and choose the programming cable's serial port.
3. Click **Read radio → Save file** to save the current codeplug and settings before editing. On a narrow screen,
   open the **Section** selector to reach the CPS pages.
4. Edit the codeplug or settings, then click **Write radio**. Keep the cable connected until the write finishes
   and the radio restarts.

For the analog receive display, use **Radio settings → Analog panel** to enable RX diagnostics, recent receptions,
and APRS status individually. Set the startup image duration using **General → Boot screen image → Display time**.
The image also needs to be loaded and **Boot screen** enabled in the radio options.

The stock CPS and its codeplug files are for the stock firmware. The [OpenGD77 CPS](https://www.opengd77.com/)
with radio type **DM32/UV008** can edit compatible codeplug data. Use the Nahü CPS for fork settings and supported
OpenDMR modes and fields such as P25 with its NAC and YSF with its transmit DG-ID.

### Interface languages

English is built in. Download extra languages and the Chinese font from
[opendmr-languages](https://github.com/va3bpf/opendmr-languages). In the CPS, connect the radio and open
**Languages → Choose folder**, then select the downloaded `languages` folder. Select the languages you want and
write them to the radio. Choose the interface language under **Options → Language**. Install the Chinese font
if your channel or contact names use Han characters, even with the menus in English.

## 6. Updating

Start OpenDMR normally, unlock the radio and leave it on the channel screen without transmitting. You can
save the current codeplug first with **Read radio → Save file**.

In the browser, choose **Flasher → Update OpenDMR → Update**. For the terminal alternative, disconnect the CPS
and run one of the following commands with the radio still on.

**Windows (PowerShell)**

```powershell
py tools/debug/fw_update.py opendmr.bin --port COM6
```

**Linux**

```bash
python3 tools/debug/fw_update.py opendmr.bin --port /dev/ttyUSB0
```

The updater writes changed sectors and restarts the radio. It keeps the codeplug and settings. With the build
without P25, saved P25 channels stay in the codeplug and their P25 transmit and receive paths are inactive.

When updating from 0.7.0 or earlier, install the languages and fonts again from the CPS. Those versions used
an earlier format.

If OpenDMR can no longer start, use [Writing the firmware](#3-writing-the-firmware) to reload the raw
`opendmr.bin` through the bootloader.

## 7. Going back to the stock firmware

Restore both backups from **the same radio** to recover its stock firmware and factory data.

In the CPS, open **Flasher → Backup and restore**, then click **Write back…** for each flash chip and select
the matching backup. Follow the off/on prompt for each write. Use the terminal if you have a 2 MB program
flash backup, which the CPS may reject because of its size.

The examples use the verified files from [Backup](#2-backup-required). For each command, power the radio off,
start the command and power the radio on without holding any keys when prompted.

**Windows (PowerShell)**

```powershell
py -u tools/backup/dm32_dump.py COM6 program backup/program-1.bin --write
py -u tools/backup/dm32_dump.py COM6 data backup/data-1.bin --write
```

**Linux**

```bash
python3 -u tools/backup/dm32_dump.py /dev/ttyUSB0 program backup/program-1.bin --write
python3 -u tools/backup/dm32_dump.py /dev/ttyUSB0 data backup/data-1.bin --write
```

By default, the program flash restore preserves the bootloader below `0xC000`. If you use the Baofeng
Firmware Loader instead, select the actual Baofeng stock firmware for your hardware. That procedure restores
the firmware only. Restoring the original data flash also recovers your stock codeplug and calibration.

## 8. Troubleshooting

- **`fw_update.py` shows `no answer`.** Check that the radio is running OpenDMR, unlocked and on the channel
  screen. Verify the port, serial permissions and cable seating. Disconnect the CPS and close any other
  serial application before retrying.
- **The backup or bootloader install never starts.** Power the radio off before each terminal command, then on
  without keys after the prompt. If the radio stays powered despite turning the knob off, reseat the battery
  before starting the next attempt.
- **The link drops during a transfer.** Try adding `--baud 115200` to the terminal command or using another
  programming cable. After an interrupted write, follow the same procedure again to verify and finish the write.
- **Chinese text shows as boxes or question marks.** Write Chinese and its font again using
  [Interface languages](#interface-languages).
- **Check which firmware is installed.** Open **Main menu → Firmware info** and scroll with ▲ ▼ or the knob to
  see the commit, the fork credit and the build time.
