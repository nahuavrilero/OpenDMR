# OpenDMR · Nahü

Nahü's fork of [OpenDMR](https://github.com/va3bpf/OpenDMR) for the Baofeng DM-32 and DM-32UV. It extends the firmware and codeplug editor with APRS reception, satellite tools, and radio and display settings.

## What this fork adds

- **APRS reception.** Decodes 1200-baud AFSK on an FM memory with an APRS profile in single watch. The channel shows the latest valid packet. **Messages → APRS** keeps the latest packet for each of the ten most recently heard callsigns, including their SSIDs. Text display supports UTF-8 and recovers Latin-1 and Windows-1252 characters in recognized fields.
- **Analog and Dual Watch.** Adds receive diagnostics, recent receptions and APRS beacon status to the analog channel panel, with visibility settings in the CPS. Adds a configurable Dual Watch toggle and marks the last receive path.
- **YSF destinations.** Press **#** in channel mode or VFO to select a saved DG-ID alias or enter 00–99 manually.
  During a call, separate RX and TX labels identify both DG-IDs. Press **SK2** to use the last valid DG-ID heard on the
  receive frequency. Manage the alias table in **CPS → YSF aliases**.
- **YSF caller identification.** The receive screen keeps the caller's callsign prominent and adds the name, city,
  state and country from the shared DMR ID database when available. The RX row shows the DG-ID and its local alias.
  Load the RadioID CSV in **CPS → DMR IDs** and write the database to the radio to enable callsign lookup. Older
  databases still work for DMR. A country prefixed with `~` is an estimate from a recognized callsign prefix.
- **GPS and APRS beacons.** The GPS icon distinguishes searching from a position fix. GPS beacons can use a valid position when speed data is unavailable.
- **Satellite passes.** Switch between the pass view with its polar plot and a dedicated large signal meter. The pass list can filter for maximum elevations above 40°.
- **OpenDMR CPS · Nahü.** A codeplug editor layout that adapts to narrow screens and touch controls. The startup image duration is configurable in the CPS and on the radio.
- **Optional build without P25.** The standard build includes P25. The separate `P25=0` build leaves P25 memories inactive while preserving them in the codeplug.
- **Firmware info.** Identifies the fork in the radio's firmware information screen.

## Screenshots

These screens were rendered from the firmware's drawing routines at 240 × 320 using sample radio, GPS, and APRS data.

<p>
  <img src="docs/fork-screenshots/channel-fm.png" width="200" alt="FM channel with receive diagnostics and recent receptions">
  <img src="docs/fork-screenshots/dual-watch.png" width="200" alt="Dual Watch with the last receive path marked">
  <img src="docs/fork-screenshots/aprs-channel.png" width="200" alt="FM channel displaying a decoded APRS packet">
</p>
<p>
  <img src="docs/fork-screenshots/satellite-pass.png" width="200" alt="Satellite pass with polar plot, elevation, and azimuth">
  <img src="docs/fork-screenshots/satellite-signal.png" width="200" alt="Satellite signal view with a large S meter">
  <img src="docs/fork-screenshots/aprs-history.png" width="200" alt="APRS receive history with one entry per callsign and SSID">
</p>

[Full gallery of 16 screens](docs/fork-screenshots/gallery.png) · [Individual PNGs](docs/fork-screenshots/)

## Hardware and interoperability checks

Both the standard build and the build without P25 were tested on the Baofeng DM-32UV hardware revision 6.

- Firmware updates and codeplug reads and writes through the CPS.
- FM and DMR transmit and receive.
- GPS and both satellite views (pass and signal).
- AFSK APRS transmit and receive, including saving the latest packet for each callsign in the APRS history.

The shared functions tested against a DM-32UV running upstream OpenDMR worked in both directions. On-radio APRS
decoding and the callsign-based history are fork features. Upstream OpenDMR can transmit APRS beacons.

The P25 label can still appear in the build without P25. P25 memories are preserved in the codeplug and their
P25 transmit and receive paths are inactive in that build.

## Documentation

- [Installation and firmware updates](docs/installation.en.md)
- [User manual](docs/manual.en.md)
- [Offline APRS tests and receiver diagnostics](tools/aprs/README.md)
- [Guía del fork en español](docs/fork.es.md)

## Credits

- **Junqiang Shi (VA3BPF / BG8AM)** and the contributors to the original [OpenDMR](https://github.com/va3bpf/OpenDMR) firmware and [OpenDMR CPS](https://github.com/va3bpf/opendmr-cps).
- **RA4FHE (Alexey)**, author of OpenDM32.
- **Roger Clark (VK3KYY)**, **Kai Ludwig (DG4KLU)**, and the other OpenGD77 contributors.
- **andynvkz**, for OpenUV008 and the flash tools, and the participants in the DM-32 forum thread.

See [LICENSE](LICENSE) and the [component licence notes](README.en.md#licences).
