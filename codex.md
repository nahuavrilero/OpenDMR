# OpenDMR code map

OpenDMR is embedded firmware for the DM-32UV radio. It does not have a JavaScript web front end or a server back end, so
there is no `apps.js` or web-server `main` file.

## Application and UI

- `src/app/main.c` is the radio application's main entry point and task setup.
- `src/app/qso_panel.c` draws receive caller cards for DMR and callsign based modes, including YSF.
- `src/services/extra_options.c` and the related settings code provide user-facing display options such as hiding caller
  place details.

## Caller identity data

- `src/services/dmr_ids.c` reads the packed caller database from the radio's flash and resolves DMR IDs. Version 2
  databases can also resolve callsigns through the packed reverse index.
- `src/services/dmr_ids.h` declares the identity lookup API and the caller information fields.
- `tools/ids/id_db.py` downloads RadioID's user list, builds the packed database, and writes it to the radio. The
  optional `--callsign-index` enables YSF caller lookups.
- `src/services/dmr_countries.c` contains the built-in DMR ID country mapping used when the packed database is absent.

## YSF caller card behavior

YSF uses the received callsign to query the OpenDMR database. On a match, the card shows name, city/state, and country.
The existing Display options → Caller's place setting hides city/state. M17 and D-STAR continue to use the short card.
