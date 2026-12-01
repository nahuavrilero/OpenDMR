# OpenDMR component licence notes

The main English README is [README.md](README.md). The notes below are from the upstream OpenDMR README.

## Licences

Each file's header decides; the full text is in [LICENSE](LICENSE):

| Part | Licence |
|---|---|
| Our own files (header with only `Copyright (C) 2026 Junqiang Shi, VA3BPF / BG8AM`: most of `src/`, including the rewritten files marked `After OpenDM32 ...`), `tools/` | BSD-style licence, clause 4: **commercial use only with Junqiang Shi's (VA3BPF's) written permission** |
| Code taken from OpenGD77 (`src/dmr/hr_c7000.*`, `src/dmr/codec.*`, `src/dmr/dmr*.c/h`, `src/services/hotspot.c`, `src/hal/util.h`; the original authors kept in the headers) | OpenGD77's BSD-style licence, **clause 4: no commercial use** |
| Files partly taken from OpenDM32 (`src/graphics/font_cjk.c`, `src/services/fm_broadcast.c`, `src/services/debug.c`; copyright OpenDM32 contributors + Junqiang Shi) | The same, **no commercial use** |
| `src/startup/crt0.S` | C-SKY's startup file, no licence statement |
| `src/graphics/fonts/roboto*.c`, `src/ui/text/text*` | Generated data (fonts below; the text tables come from OpenGD77's language files) |
| `src/freertos/` | FreeRTOS, MIT |
| `vocoder/` | Our own; the decoder is ported from mbelib (ISC). AMBE+2 is DVSI's patented technology: search the patents before any commercial use |
| `p25/` | Our own; the IMBE parameter decoding and tables ported from mbelib, the positions in the frames from DSD (ISC). IMBE is DVSI's technology too: the same |
| `ysf/`, `src/services/ysf_*` | Our own, from Yaesu's public "Amateur Radio Digital Standards"; of MMDVMHost and other open implementations only their facts (numbers, tables) were read, no code. YSF voice is AMBE+2: as `vocoder/` |
| `nxdn/`, `src/services/nxdn_*` | Our own, from the public NXDN TS 1-A specification only, no one else's code. NXDN voice is AMBE+2: as `vocoder/` |
| Fonts `tools/fonts/ttf/` | Roboto Condensed and Noto Sans SC, both SIL Open Font License 1.1 (licence texts in the same folder) |

So the firmware as a whole **can't be used commercially** for now: that would at least need a new DMR engine and
hotspot, and the AMBE+2 patents checked.
