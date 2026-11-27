# WCW Backstage Assault Save Editor

Experimental Python/Tkinter editor for 16 KiB raw WCW Backstage Assault PS1 saves and compatible PC recompilation saves.

## Running

Install Python 3 with Tkinter on Windows, then run `Launch_WCWSaveEditor.bat` or `python src/WCWSaveEditor.py`. Keep the `resources/` directory alongside `src/`. Back up your save before editing.

## Features

- Wrestler, costume and arena unlocks
- CAW names, attributes, appearance and move-set transfers
- 308-byte legacy and 310-byte extended move-set backup support
- CRC16 validation and repair
- Read-only save icon preview and raw data inspection

## Research

Current editor checkpoint: v20. Research checkpoint: Stage 137. Historical ZIPs preserve available previous versions and research. See [development history](DEVELOPMENT_HISTORY.md), [research notes](research/RESEARCH.md) and [test results](tests/TEST_RESULTS.txt).

GUI and in-game compatibility remain unverified. Some field labels and editing features are experimental. Next research: Stage 138, category resources and runtime motion classification.

Related PC port: https://github.com/khant735/WCW-Backstage-Assault-RECOMP

## Repository layout

- `src/`: current editor source
- `resources/`: CSV databases and binary presets
- `research/archives/`: historical research checkpoints
- `previous-versions/`: editor version archives
- `tests/`: recorded test results
- `docs/`: import documentation
