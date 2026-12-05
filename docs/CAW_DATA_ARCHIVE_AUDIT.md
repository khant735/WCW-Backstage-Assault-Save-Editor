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

## Native loader follow-up — 2026-12-05

This supersedes the preceding statement that no native consumer had been identified. Reopened the Save Editor's archived Stage 79, 84, 85, 93–102 reports and checked the actual generated FLUFF code in RECOMP, `generated/overlays_static_0001.c` (lines 638016–644040) and `generated/SLUS_012.74_full_30.c`, `full_33.c`. Original FLUFF load base from Stage 79 is 0x800B1B20, not the overlay label 0x800B1000; mapping file offset 0x5E328 therefore maps to 0x8010FE48. Native code explicitly loads that address at 800EDACC, 800EDB28, 800EDC48.

- 800ED590 calls 80071FB8 at 800ED5AC, stores returned archive pointer at 80113758 and calls 800ED760 at 800ED5C4 with destination 80113768.
- 800ED760 uses 80071520 four times (800ED7A0, 800ED7F0, 800ED818, 800ED950). The first resource is copied as 20 bytes; the second supplies the group triples; the third supplies defaults; the fourth is the nested costume archive. This matches the four actual cawbin.big children in order (cawhead.bin, cawgroup.bin, cawcolor.bin, cawcobin.big). Exact filename strings at 800BA394/A3A0/A3B0/A3D8 not reread from raw FLUFF.OVR, so name association is structural rather than a direct string verification.
- 800ED830–840 allocates group_count*4 = 160 bytes. 800ED860–934 sets a null pointer for groups with zero parameters, otherwise stores the current default-data pointer and advances four bytes per parameter per selection. Thus the group-major, selection-major, parameter-major **storage** order is supported by native loops, not just length arithmetic. 40 pointers: 10 null, 30 non-null; all 7144 bytes accounted for. Runtime header +8, +12, +16 become group, nested archive, and default pointer-table addresses respectively. On-disc these 12 bytes are zero. 800ED958 uses **LHU** at header+6: stride is LE u16, not a one-byte field. 800ED964 multiplies by header+1 (4 slots) to allocate 984 bytes; pointer stored at 8011375C.
- 800ED9B0 uses nested archive pointer at header+12. 800EDA54 calls 80071520 with a1=0 and a2=low-byte wrestler index; 80071520 explicitly supports ordinal lookup when a1 is null (BIGF branch 80071628–34). 800EDA68 calls 80065CCC (wrapper for size reader 80065C04); 800EDA80 calls 80070580; 800EDA94 calls 80065BE4 (wrapper for dispatcher 80065AE0). 800EDAA4 multiplies the u16 stride by low-byte costume slot. All 64 actual ordinal entries decode to 984 bytes, and their filenames match the ordinal. Directory order is semantically significant.
- 800ED9B0 is the native converter recovered in Stage 79/84: FF selectors become zero, selector destination +0x171+mapped index; 800EDB80–BC4 substitutes three special four-byte values with zero; 800EDBD4–BF8 writes at +0x1A0+12*mapped index+4*parameter index. 800EDC2C/30 initializes +0x192/+0x194 to 10 and the flagged-group loop computes 10 minus source trailing value. This is lossy; never reconstruct the archive solely from converted save records. 800ED624 calls the converter at 800ED66C, then performs additional adjustments before copying 0x398 bytes to the caller's destination. Direct callers of 800ED624 at 800C99F8, 800CA000, 800D1B10.
- **New unresolved accessor:** 800EDCDC loads the default pointer table at 800EDD24–30, reads group parameter count at 800EDD4C, multiplies low-byte a2 by that count at 800EDD54, and adds the product directly to the byte pointer at 800EDD68. The unsigned comparison at 800EDD5C is count < low-byte a3, and 800EDD64 skips the copy if false. No explicit multiplication by four or addition of a3 to the source address is present in this path. This differs from the Save Editor's candidate conventional indexing formula. Do not silently correct native instructions or assert that the editor's default-application behavior is verified. Need caller argument provenance, reachability and native execution before changing it.

### Reproducible test

`python tools/caw_native_layout_audit.py /path/to/CAW_DATA.BIG` executed on the original 128182-byte archive: 40 group pointers (10 null, 30 non-null), 7144 default bytes, 64 ordinal lookups, 984 bytes per decoded record, 256 slots of 246 bytes. This is a Python layout model, not execution of the MIPS routine. Original exact archive hash remains unchanged. No new UI or save-writing behavior enabled. No encryption established. Native field names and the accessor behavior remain unresolved.

## Default accessor caller follow-up — 2026-12-05

- Complete line-range scan of `generated/overlays_static_0001.c` (751624 lines) found one direct JAL to 800EDCDC, at 800E8264 (generated line 571181). This is a call-site result for this translation unit only, not a proof that no indirect or cross-overlay caller exists.
- 800E8214 calls 800E8164 to obtain a loop bound. 800E8224 masks the first input to a byte; 800E821C preserves the second. 800E8230 initializes the counter to zero. At 800E8254–68 the accessor receives a0=SP+0x10, a1=first input byte, a2=second input byte, a3=zero-based loop index. The loop increments at 800E8274 and compares its low byte against the low-byte bound at 800E82AC. The bound helper 800E8164 looks up an input in the table at 8010FB44 and returns a byte from 801020C8 (or zero for excluded/unmatched cases). The caller's table has not been independently recovered from raw FLUFF, so do not assume this bound equals the on-disc group's parameter count.
- Returned bytes are combined little-endian at 800E8278–82A0 and passed to 80041BD8 at 800E829C. In `generated/SLUS_012.74_full_17.c` (function starts line 6502), the downstream setter masks both indices to bytes, loads the pointer stored at 8009F708, and writes four bytes at pointer + 12*first_index + 4*loop_index. Thus the accessor output is actually consumed, rather than discarded. 800E87A4 calls 800E8214 after a sequence of other update calls.
- Embedded opcode evidence: 800EDD4C=90630001 (LBU parameter count), 800EDD54=00430018 (MULT), 800EDD5C=0062182B (SLTU count < index), 800EDD64 tests the resulting register for zero, 800EDD68=010A4021 (ADDU pointer and unscaled product). The destination scratch tuple was initialized to zero at 800EDCEC. If the group is invalid, pointer is null, or the comparison is false, the function copies that zero tuple. If the comparison is true, it reads four bytes starting at group_base + low_byte(a2)*parameter_count, with no explicit factor of four or a3 offset. This is an observed static discrepancy, not a correction proposal.
- `python tools/caw_default_accessor_audit.py /path/to/CAW_DATA.BIG` tests every **conventional** in-range tuple index: 1786 tested; none satisfies the native read predicate. Of the stored tuples, 128 are nonzero and 1658 zero. First counterexample is group 1, selection 1, parameter 0, cawcolor.bin offset 4, bytes 05170400. This comparison assumes archive-coordinate arguments, not the actual caller's recovered UI mapping. It does not claim that all live calls return zero.
- Static caller and destination are now identified. No live MIPS execution, original overlay opcode comparison, table mapping, or proof of actual runtime behavior was available. No editor UI, save-writing behavior, or executable changed. Archive round-trip status remains exact; runtime accessor semantics remain pending.

Next archive: CAW_PSX.BIG (LBA 134801). Earlier conversation reports a BIGF archive with 1622 top-level entries, but the original bytes are unavailable in the current workspace; this historical result is not a byte-exact round-trip certification.
