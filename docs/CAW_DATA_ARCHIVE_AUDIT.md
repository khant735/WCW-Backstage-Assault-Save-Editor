# CAW_DATA.BIG audit checkpoint — 2026-12-05

Scope: USA SLUS-01274 supplied archive. Read-only research and independent reconstruction; no game assets added by this checkpoint. Run `python tools/caw_portable_audit.py /path/to/CAW_DATA.BIG` without Python optimization (`-O` disables assertions).

## Verified archive and layout

Original and independently reconstructed archive: 128182 bytes, SHA-256 `f3f3aa6bacedf7b11889838d0743bad7fd2aef3e6ad29e7395928e46c86a702f`. Every byte matches. 92 RefPack streams and six BIGF containers encountered per reconstruction traversal.

| Resource | Verified structure |
| --- | --- |
| cawhead.bin | 20 bytes; first seven unsigned bytes correspond to 64 roster records, 4 slots, 40 groups, 51 parameter tuples, 2 trailing bytes, 204 parameter bytes, 246-byte slot stride |
| cawgroup.bin | 120 bytes; 40 three-byte descriptors (selection count, parameter count, flag) |
| cawco000.bin–cawco063.bin | 64 records, 984 bytes each; four 246-byte slots per record |
| cawcolor.bin | 7144 bytes; 1786 four-byte tuples, exactly sum(selection_count * parameter_count) across groups |
| wrestler.bin | 70260 bytes; matches combined standalone group, costume and default-parameter data |

wrestler.bin offsets, zero-based and end-exclusive:
- 0x0000–0x0006: header, including bytes +4 and +5 (4 slots, 40 groups).
- 0x0006–0x007E: group descriptors, exact standalone match.
- 0x007E–0x0080: two bytes preserved.
- 0x0080–0x008C: three LE u32 counts (64, 51, 2).
- 0x008C–0xF68C: 64 * 984 = 62976 bytes of costume presets.
- 0xF68C–0x11274: 7144 bytes of defaults.

Each 246-byte costume slot consists of 40 selector bytes (0x00–0x27), 51 four-byte parameter tuples (0x28–0xF3), and two trailing bytes (0xF4–0xF5). Across 256 slots, all 10240 selectors are in the corresponding descriptor's range except 19 FF sentinels. Meaning of FF is not newly proven by this audit. Flags occur in group descriptors 21 and 31. Total parameter count = 51; total flag count = 2. This layout was already used by the Save Editor's Stage 88 importer; this is independent validation, not a new claim of discovery.

## Cross-repository consistency

Fetched the Save Editor's current `src/WCWSaveEditor.py`, `research/RESEARCH.md`, and three resource files. Binary content comparison against the supplied archive:
- `resources/costume_presets.bin` equals all 64 combined costume records, byte for byte.
- `resources/default_parameters.bin` equals cawcolor.bin byte for byte.
- `resources/group_mapping.csv` contains the exact same first three descriptor bytes for each of 40 groups; its destination offsets and semantic labels are not independently certified by this comparison.
- The current importer divides by the 246-byte slot stride, consumes 40 selectors and 51 four-byte tuples, and handles two trailing values. Existing Stage 88/89 behavior and Stage 108 tint observations remain intact; no new save-editing behavior enabled.

## Native consumer search

Scanned generated SLUS full shards 00–38 for explicit 984-byte constants (and scanned much of the executable for literal filename strings). Scanned generated/overlays_static_0001.c in line ranges for explicit stride constants and resource filenames. No positively identified archive consumer yet. Examples to exclude from stride evidence:
- 80068100: a store at GP+984, not proof of indexing a costume record.
- 800C9CB4 and 800D1960: stack-frame stores at SP+984.
- 800EFD4C and 800F04BC: writes of halfwords to fixed offsets +246/+984 within initializer 800EFC64; not proof of costume stride.
- Prior geometry-processing functions 8001A37C, 80019FE8, 8001AC38, 80019C80 and 8001AA08 do not establish on-disc field semantics.

Existing Save Editor research documents the FLUFF overlay mapping table at file offset 0x5E328 (Stage 83), the experimental normalization in Stage 88, candidate defaults ordering in Stage 89, and native tint processing at 800ECEAC–800ECF80 (Stage 108). These are useful leads; retain existing evidence and qualifications. Native table consumer could derive sizes dynamically from the header rather than embedding 246 or 984 as immediates. Need trace archive entry lookup, pointer provenance, default selection ordering, and four-byte parameter interpretation. No live gameplay or Windows GUI validation performed.

## Status

Archive reconstruction and serialized table structure verified; full native field/label semantics and runtime behavior not certified. Do not equate the on-disc 246-byte slot with the save's 0x398-byte CAW record. Next: trace the existing FLUFF mapping table and loader rather than repeat byte-exact archive reconstruction.
