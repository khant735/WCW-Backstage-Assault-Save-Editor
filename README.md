# WCW Backstage Assault Save Editor

Save editor for 16 KiB raw WCW Backstage Assault PS1 saves and compatible PC recompilation saves.

## Development update — transition to native C++ (8 December 2026)

Active development has shifted from Python/Tkinter to a full native C++20 port following a suspected false-positive Windows Defender detection in the final Python application build before the transition.

The affected [Windows Save Editor build #435](https://github.com/khant735/WCW-Backstage-Assault-Save-Editor/actions/runs/47945844259) completed successfully on 7 December 2026, but the packaged executable was subsequently quarantined repeatedly on the developer's Windows system.

### Reported Windows Defender detection

| Field | Reported value |
| --- | --- |
| Detection | `Behavior:Win32/DefenseEvasion.A!ml` |
| Threat ID | `2147738096` |
| Severity | Severe |
| Category | Suspicious behaviour |
| Affected file | `WCWBackstageAssaultSaveEditor.exe` |
| Action | Quarantined |
| Date | 7 December 2026 |
| Build | #435 — Python 3.12 / PyInstaller 6.12.0 |

The project treats this as a suspected false positive, potentially associated with the self-extracting Python/PyInstaller packaging. Microsoft has not independently confirmed that classification, and the precise trigger has not been established. This is not a detection of Python itself. A successful build is not proof of malware absence.

### Native development

The [native-cpp branch](https://github.com/khant735/WCW-Backstage-Assault-Save-Editor/tree/native-cpp) is now the focus of development. The goal is full feature and interface parity with the original editor, using native Win32 controls, C++20, CMake/MSVC and the existing Vulkan rendering technology, without requiring Python, Tkinter or PyInstaller at runtime. The original Python implementation and research remain available for reference. Native compilation does not guarantee that antivirus false positives will never occur.

The screenshots and feature descriptions below document development milestones, including the original Python implementation and ongoing native port.

## Screenshots

### Animation Move Viewer — first working build (Work in Progress) — 13 December 2026

![Preliminary Animation Move Viewer — first working build](Screen_Recording.gif)

The animated GIF above demonstrates the first working build of the preliminary **Animation Move Viewer** in the WCW Backstage Assault Save Editor. This marks the beginning of animation playback development, extending the existing 3D model viewer towards previewing wrestler moves and animations outside the original PlayStation game.

This is an early work-in-progress demonstration, not a finished animation viewer. Further development is required to improve animation decoding, skeletal transformations, playback accuracy and compatibility across the full roster, costumes and move sets.

### Game Assets browser and recursive extraction — 6 December 2026

![Game Assets browser displaying 48 entries in FE_ONCE.BIG, with tranlogo.psh selected](Screenshot%202026-12-06%20031138.png)

Browse original game assets directly from a BIN/CUE disc image, ISO, extracted directory or mounted BIG archives. This example shows the 48 entries inside `FE_ONCE.BIG` from the USA disc, with `tranlogo.psh` selected at entry 000044.

- **Open / Navigate:** mount assets, verify the embedded expanded disc map, browse supported nested archives and return to previous directory levels. The numbered entries distinguish repeated filenames.
- **Preview:** inspect supported textures and portraits, including native PlayStation image formats, without first extracting them.
- **Entry tools:** inspect entries, search the disc map and export stored bytes or supported decoded data.
- **Extract game structure:** recreate the disc directory hierarchy, recursively extracting supported nested archives into their corresponding folders while preserving original archive bytes separately.
- **Extract all mounted:** recursively process mounted assets using the available archive and compression decoders. Unsupported payloads can still be retained as stored files.

### Resizable image and texture previewer — 6 December 2026

![Side-by-side original and recoloured WCW logo from tranlogo.psh, enlarged using bicubic filtering](Screenshot%202026-12-06%20031058.png)

The new viewer displays the original and adjusted versions of `tranlogo.psh` side by side. The native SHPP texture is **307 × 120 pixels**, displayed at **4.16×** magnification with bicubic filtering. Independent red, green, blue and alpha adjustments create the blue/cyan variation on the right without changing the original game asset.

- **Resizable viewing:** automatic fit-to-window, native 1× display, 1×–16× zoom slider, fine −/+ steps, pointer-centred mouse-wheel zoom and drag-to-pan.
- **Comparison:** show Original, Adjusted or Both; nearest-neighbour, bilinear and bicubic filtering affect only the preview.
- **Image adjustments:** select a CLUT palette or available image/glyph/mask index, rotate in 90° steps, adjust RGBA channels independently (0–200%), and mirror horizontally or vertically. Reset restores the original settings.
- **Image information:** decoded source size, detected format, image mode, image and palette counts, native dimensions and current magnification.
- **Fullscreen:** double-click the preview or press F11; Esc returns to windowed mode.
- **Export adjusted PNG:** save the adjusted image at its native pixel dimensions, independently of display magnification and filtering. Transparent areas are shown against a checkerboard.

### New and improved 3D model previewer / viewer — 4 December 2026

![Updated 3D model viewer with camera controls, compass and XYZ radar](Screenshot%202026-12-04%20082848.png)

The experimental 3D viewer provides interactive inspection of wrestler and CAW model assets, with Vulkan GPU and software rendering options.

- **Camera controls:** independent yaw, pitch and roll (0–360°), zoom (0.15×–12×), and X, Y and Z viewport position offsets (−4096 to +4096). Sliders and −/+ buttons allow fine adjustments.
- **Live compass (right):** rotating directional display with heading, pitch and roll, including an artificial horizon for orientation. Direction preset buttons provide quick camera alignment.
- **XYZ radar (left):** a separate rotating 3D orientation and position guide below the green performance overlay, with colour-coded signed axes and live viewport offsets. The radar adapts to the available viewport size.
- **Grid and axes:** visual reference guides for model orientation and placement.
- **Fullscreen:** inspect the render viewport without the surrounding editor controls.

### Roster and costume preview / export
Choose one of the roster records and its four costume slots, then select a local
model folder containing `costuNNN/wrestler.obj` (or `body.obj`), or assign a
local OBJ explicitly to the selected slot for the current session. The viewer
loads its referenced local MTL and diffuse textures. **Export original OBJ /
MTL / PNG** creates a fresh folder with `wrestler.obj`, `wrestler.mtl` and
`atlas.png`, retaining original vertex coordinates rather than camera transforms.
Multiple diffuse textures are packed with edge padding and UV remapping;
repeating UVs outside the unit range on multi-material models are reported
rather than silently altered. This exports the loaded original mesh and diffuse
textures, not interactive lighting, camera changes, VRAM overrides, recolours,
normals, rigging or animation. Native assembly of all stock game wrestlers
from game archives is not implemented. **Mount original BIN / CUE / ISO** in
the roster window and **Inspect selected costume native resources** to resolve
the selected costume's nested BIG archive and 246-byte preset directly from
the disc. The inspection window lists original PUP textures (including
duplicate occurrences), raw selectors, and the shared V3O geometry library.
The roster preview resolves the selected preset's native skin tone from
`CAW_DATA.BIG/skinpals.big` by hexadecimal selector (not archive order), and
loads the eight matching body-bank skin PUPs. The **Composited body regions** tab now stacks the costume's ordered layers
over that skin base, treating the game's green palette sentinel as transparent.
It preserves repeated arm/kneepad occurrences and includes skin-only regions.
Preset group 5 also loads the original shared face paint/mask PUP from
`CAW_PSX.BIG` into the head stack (including Sting, Vampiro and La Parka).
The individual PUP tab lists this shared source as well. Face paint now applies
the preset's palette masks using the original integer recolouring algorithm
(including Booker T's custom camouflage colour). The same algorithm now uses
the costume-specific colour tuples and source palette limits for clothing and
accessory layers, including Hogan's fourth shirt and pants and Sting's fourth
pants.
The separate **Individual costume and skin PUPs** tab retains the previous
layer-by-layer diagnostic. Both standalone previews default to reading orientation
for rear-leg textures and offer a **Mirror horizontal** checkbox to compare
against native atlas orientation. Atlas bindings and extracted bytes are unchanged. All 256 stock costume archive orders were matched
to the native region descriptors. This is still a preview, not an exact final
GPU CLUT reconstruction; shared palette interactions and special cutout
operations remain incomplete.
Individual PUP images and supported V3O local-space candidates can be previewed;
the geometry list is not a verified automatic body/hair association.
**Bind textures to V3O (manual atlas)** lets you select one geometry resource
and place local costume texture images at explicit X/Y coordinates on the
256 × 256 diagnostic atlas, then open the textured geometry in the existing
3D viewer. Placement is checked for overlap and bounds. This uses the
existing candidate UV decoder; it does not infer the original placement,
shared GPU palette interactions, special cutout operations, or skeletal pose. **Save binding** remembers the selected
geometry and atlas coordinates for that costume. After mounting the same
local disc, **Preview saved texture binding** restores the profile directly
from the roster window. Exact resource paths, stored-byte hashes and decoded
dimensions are checked; profiles contain no asset bytes. Existing native profiles referencing costume layers now use their full
composited body region at the stored coordinates. New region bindings hash
all contributing source layers, palette and preset. Region bindings saved before face paint or clothing recolouring must be
re-saved for affected costumes because the source dependency hash has changed. Existing external OBJ/PNG
packages are not recoloured automatically. A profile must first
be configured for each costume; the editor does not infer placement.

### Mouse and keyboard controls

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
  **.psh texture finder / viewer** also uses the resizable zoomable viewer.

  Open it from Game Assets → Preview to discover named `.psh` textures across mounted
  discs, BIG archives and extracted directories, including supported nested and
  RefPack-wrapped BIG containers. Expand filename-based categories such as
  numbered portrait candidates, numbered 3D archive textures, arena/level, logos,
  loading screens, wireframes, controller/help icons, HUD and menu textures.
  **Arena textures → Named arenas** groups Bathroom, The Block, Loading Bay,
  Locker Room, Broadcast Room, Parking Garage and Truck Area, each with General,
  Won (W_) and Lost (L_) loading screens. **Level IDs (arena names unverified)**
  groups seven base level PSHs and 36 recovered state variants by Level 1–7.
  The bundled [arena texture map](resources/arena_texture_map.csv) records the
  source of each association, including the recovered
  [level-state mapping](research/recovered-text/WCW15B30_level_state_mapping.csv).
  Named arena-to-level-ID correspondence and the 321 numbered MOD3D textures
  remain unverified; they are not assigned to arenas by guesswork. Other loading
  screens retain their General/Won/Lost categories. Expand/collapse all traverses
  every level of the hierarchy.
  **Embedded PUP textures** discovers RefPack-compressed or loose `.pup`
  files, validates the embedded SHPP at offset 0x310 and previews the original
  indexed texture with its palette. Groups preserve CAW_PSX.BIG, CAW_DATA.BIG
  and COSTUMES.BIG provenance and filename prefixes; repeated costume entries
  remain separate. The reference Filelist contains 5,879 PUP occurrences in
  addition to 637 named PSH members. PUP recolour masks remain in the original
  wrapper and are not treated as separate PSH textures. Unsupported wrappers
  are reported as scan errors. Mount individual PUP or PSH files with Add BIG / PUP / PSH files, or scan a disc/extracted directory.
  Entries are naturally sorted (2 before 10), duplicate names retain their source
  paths. Multi-image PSH files expand to show their internal image names in
  directory order, with an image-index selector and paged clickable thumbnails.
  `DATA.BIG/wcwicons.psh` is grouped under **Save icons**: its three named
  textures (0000, 0001, 0002) form the animated memory-card save icon. Play/Stop
  previews this sequence at the editor’s 250 ms frame interval. Other multi-image
  containers are not assumed to be animations. **Export all textures as PNG**
  writes individual native-size images into a new folder with index-prefixed
  names; unsupported images are reported and existing exports are not overwritten.
  The categories
  are heuristics, not verified runtime usage or wrestler IDs. Images decode on
  selection; unsupported PSH entries remain listed with an explanatory error.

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

### Generic indexed PNG atlas and RAM diagnostics

In **Game Assets → Preview → Indexed PNG atlas**, select user-authored indexed PNGs,
choose an atlas size (256 × 256 by default), and export PNG plus JSON placement metadata.
For a user-authored OBJ whose material names exactly match the selected PNG filenames,
**Pack user OBJ + open 3D Preview** produces a separate OBJ/MTL/PNG package with remapped UVs.
Repeating UVs outside 0–1 are rejected. This workflow does not automatically bind native
game costume resources.

**Game Assets → Preview → RAM texture diagnostics** lists candidate PS1 GPU texture-page
and CLUT references from a 2 MiB raw RAM snapshot. Direct packet links are evidence of
structural consistency, not proof of GPU submission.
