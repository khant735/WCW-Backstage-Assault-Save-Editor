# WCW Backstage Assault Save Editor

Experimental Python/Tkinter editor for 16 KiB raw WCW Backstage Assault PS1 saves and compatible PC recompilation saves.

## Screenshots

### New and improved 3D model previewer / viewer — 4 December 2026

![Updated 3D model viewer with camera controls, compass and XYZ radar](Screenshot%202026-12-04%20082848.png)

The experimental 3D viewer provides interactive inspection of wrestler and CAW model assets, with Vulkan GPU and software rendering options.

- **Camera controls:** independent yaw, pitch and roll (0–360°), zoom (0.15×–12×), and X, Y and Z viewport position offsets (−4096 to +4096). Sliders and −/+ buttons allow fine adjustments.
- **Live compass (right):** rotating directional display with heading, pitch and roll, including an artificial horizon for orientation. Direction preset buttons provide quick camera alignment.
- **XYZ radar (left):** a separate rotating 3D orientation and position guide below the green performance overlay, with colour-coded signed axes and live viewport offsets. The radar adapts to the available viewport size.
- **Grid and axes:** visual reference guides for model orientation and placement.
- **Fullscreen:** inspect the render viewport without the surrounding editor controls.

#### Mouse and keyboard controls

| Input | Function |
| --- | --- |
| Left mouse drag | Rotate yaw and pitch |
| Right mouse drag | Pan horizontally and vertically |
| Mouse wheel | Zoom in / out |
| Double-click viewport | Toggle fullscreen |
| Left / Right | Yaw |
| Up / Down | Pitch |
| A / D | Roll |
| W / S | Y position |
| Shift + Left / Right | X position |
| Shift + Up / Down | Z position |

Individual keypresses move by one unit or degree. Holding a key starts repeating after 400 ms, with gradual acceleration and a 50 ms repeat interval. Rotation steps increase to 8° and position steps to 180 units, compensating for the larger XYZ range. Releasing the key or losing viewport focus clears held-key movement.

### Save Editor v20.1 — main window

![Save Editor v20.1 showing animated icon preview, save metadata, CRC16 validation and hex table](screenshots/save-editor-v20.1.png)

### Additional screenshots — 1 December 2026

![Save Editor screenshot captured at 14:14:56](Screenshot%202026-12-01%20141456.png)

![Save Editor screenshot captured at 14:16:09](Screenshot%202026-12-01%20141609.png)

## Running

Install Python 3 with Tkinter on Windows, then run `Launch_WCWSaveEditor.bat` or `python src/WCWSaveEditor.py`. Keep the `resources/` directory alongside `src/`. Back up your save before editing.

## Features

- Wrestler, costume and arena unlocks
- CAW names, attributes, appearance and move-set transfers
- 308-byte legacy and 310-byte extended move-set backup support
- CRC16 validation and repair
- Read-only save icon preview and raw data inspection

### Game Assets image preview

Select a supported texture or portrait and choose **Preview image**. The resizable
viewer opens in fit-to-window mode (including enlargement of small PS1 textures).
Use **Original / Adjusted / Both** for individual viewing or side-by-side comparison.
The pane heading shows the native dimensions and actual display magnification.

- **Fit**, **1×**, zoom slider (1×–16×), and −/+ fine steps.
- Mouse wheel zooms around the pointer; left-drag pans oversized images.
- **Nearest** preserves pixel edges; **Bilinear** and **Bicubic** smooth the display.
- Double-click the image or press **F11** for fullscreen; **Esc** exits fullscreen.
- Transparency appears over a checkerboard. Display zoom and filtering do not
  change the decoded pixels or the native-size adjusted PNG export.
- Palette/image index, rotation, mirroring and RGBA adjustments remain available.
  **Portrait candidates** also uses the resizable zoomable viewer.

## PS1 memory cards and extracting a raw save

The [WCW Backstage Assault PC recompilation](https://github.com/khant735/WCW-Backstage-Assault-RECOMP) uses the original PlayStation 1 memory-card system. Its `game.toml` specifies `memcard_dir = "saves"`; memory-card images can be stored as `.mcd` files. **An `.mcd` file represents a whole memory card, not an individual WCW save.**

A standard PS1 memory card is **128 KiB (131,072 bytes)**, while game saves occupy one or more **8 KiB (8,192-byte) blocks**:

| Item | Size | Purpose |
| --- | ---: | --- |
| PS1 memory-card image (`.mcd`) | 128 KiB | Complete virtual memory card containing multiple save slots |
| One-block game save | 8 KiB | Individual save extracted from one block |
| Two-block game save | 16 KiB | Individual save extracted from two blocks |
| `WCWBackstageAssault.sav` (raw save) | 16 KiB | Format expected by this editor (two blocks) |

The original PS1 memory-card filename is `BASLUS-01274WCWBSA`. MemcardRex can extract this entry as a RAW single save. Rename the extracted file to `WCWBackstageAssault.sav`; both names refer to the same 16,384-byte raw save after extraction, with no further format conversion required.

### Extracting a WCW save with MemcardRex

1. Find and back up the PC port's `.mcd` memory-card file in its configured `saves` directory.
2. Open the card in [MemcardRex](https://github.com/ShendoXT/memcardrex), a separate PS1 memory-card editor.
3. Locate **WCW BACKSTAGE ASSAULT SAVE DATA** (game identifier `BASLUS-01274WCWBSA` / `SLUS-01274`). The known WCW save uses **two blocks**.
4. Select that save and use MemcardRex's **export save** function. Choose **RAW single save** rather than exporting the complete memory-card image or a headered single-save container.
5. Confirm that the extracted WCW save is exactly **16,384 bytes (16 KiB)**, then open it with the WCW Backstage Assault Save Editor. Export it as a single file named `WCWBackstageAssault.sav`. This is the raw game save, not a complete memory-card image.
6. Keep the original `.mcd` and an untouched copy of the raw save. After editing, the raw save must be imported into a compatible memory-card image before using it in a setup that expects `.mcd` files.

**Important:** This editor currently expects the extracted **two-block, 16 KiB raw save**, not a 128 KiB `.mcd` or a generic one-block file. The mention of one-block saves describes the PS1 format generally; it is not a claim that this WCW editor accepts an 8 KiB save. File extensions such as `.bin` or `.sav` are not enough to identify the file format—verify the actual file size and contents.

MemcardRex supports `.mcd` cards and RAW single-save import/export. It is a third-party utility and is not bundled with this editor.

## Research

Current editor checkpoint: v20. Research checkpoint: Stage 137. Historical ZIPs preserve available previous versions and research. See [development history](DEVELOPMENT_HISTORY.md), [research notes](research/RESEARCH.md) and [test results](tests/TEST_RESULTS.txt).

GUI and in-game compatibility remain unverified. Some field labels and editing features are experimental. Next research: Stage 138, category resources and runtime motion classification.

Related PC port: https://github.com/khant735/WCW-Backstage-Assault-RECOMP

## Repository layout

- `screenshots/`: application screenshots
- `src/`: current editor source
- `resources/`: CSV databases and binary presets
- `research/archives/`: historical research checkpoints
- `previous-versions/`: editor version archives
- `tests/`: recorded test results
- `docs/`: import documentation

### Expanded disc map and raw extraction

Game Assets → Open accepts the original BIN/CUE or a 2048-byte-sector ISO.
The embedded `resources/Filelist.txt` mirrors `docs/research/disc-index/Filelist.txt`:
20 reference root files, 7,378 BIGF member occurrences, and 8,075 internal
structural records. Game Assets → Open → Verify built-in FileList checks ISO
extents, reference root SHA-256 hashes, nested directory offsets and signatures,
and bounded internal record slices. The Entry tools menu provides expanded-map
search and raw export of selected or all mounted entries, optionally recursing
through supported stored archive directories. Raw export retains the original
container as well as its indexed children; decoded extraction remains separate.
Duplicate names are distinguished by ordinal. Outputs go into a new directory,
never overwrite existing files, and report extraction errors.

The ISO9660 directory is authoritative for filesystem browsing, including the
56 entries excluded from the reference map (audio archives, XA streams and
padding). XA exports from a raw BIN preserve complete 2352-byte sectors rather
than stripping the XA headers. Internal records are binary slices, not
independent disc files or necessarily decoded assets. Unsupported formats can
still be exported as stored bytes. No game payloads are distributed with the editor.

Local test: `python -m unittest discover -s tests -v`. To additionally test an
original disc, set `WCW_TEST_DISC` to the original BIN or CUE path before running.

**Extract game structure** in the Game Assets toolbar exports the currently
opened disc into a new `WCW Backstage Assault` folder. Recognized nested
containers become directories with their original names (for example
`COSTUMES.BIG/costu000.big/heads01B.pup`); ordinary files retain their names
and ISO directory paths. Only invalid Windows filenames and collisions are
renamed. Original container bytes are retained under `_original_archives`,
and `extraction_manifest.jsonl` records source names, offsets and hashes.
Recognized RefPack-wrapped containers can be traversed; other undecoded
payloads remain stored files. Extraction errors are reported separately.
