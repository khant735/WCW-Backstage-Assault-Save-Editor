# MOD3D.BIG — disc file 16

Status: **EXACT_STRUCTURAL_MODEL_SEMANTICS_PENDING**. Read-only verification; no game assets are emitted or committed.

## BIGF envelope

- Physical length 10,169,992 bytes; declared logical length 10,169,990.
- 485 entries, directory ends at 8,350; first payload at 8,352, two zero alignment bytes.
- Occurrence order preserved, including two distinct `vssver.scc` entries.
- Original SHA-256: `b43e5f559290088a0062ba566b6e57a3fa5dbfac65afa0000b8ec018124061bb`.

## SHPP/PSH

Existing `fe_psh_archive_audit.shpp` verifies all 366 containers and 2,017 image blocks, including independently encoded RefPack command streams (1,790 exact); no new compression mode. Counts: 0xC1 1,516; 0xC0 274; 0x40 129; 0x41 98. Original alignment residue is retained. No images exported.

## Standalone V3O

110 type-0x7130 records; 26 groups each, 21 models with quads. The 56-byte little-endian header uses `<6H11I`. Group descriptors begin at 56; 26 twelve-byte rows end at 368. Logical counts sum to the header vertex count. Adjacent group boundaries demonstrate 8-byte vertex slots and 12-byte normal slots; 17,957 logical vertices and 22,657 physical slots (the extra 4,700 slots are not fully interpreted).

Primary index records are 8 bytes; quad or triangle indices use a multiple-of-four encoding and are bounded by the logical count. Secondary triangle index records use raw bounded indices with terminal 0xCDCD. Counts: 23,464 primary triangles, 6,475 secondary triangles, 2,724 quads, 1,925 eight-byte link rows. Triangle packet arrays are 40 bytes per record and quad packet arrays 52 bytes per record; paired arrays are byte-identical for every applicable standalone model. Each model has an unidentified 160-byte tail.

These checks corroborate the existing Save Editor V3O candidate analysis of headers, groups, index modes and packet extents. The verifier does not invoke the model exporter, render geometry, or infer full skeleton transformations, physical-slot semantics, packet fields or trailing/link semantics. It repacks the header, group and index framing, leaving geometry, packet arrays and unknown fields opaque.

## BSE arena envelopes

Seven containers; a 16-byte header `<4I` (0xBA, count, zero, 16) precedes count 12-byte rows `<III` (uninterpreted identifier, zero, absolute offset). First offset is exactly the directory end, all offsets strictly increasing and bounded by file end. Member counts by Level1–7: 68, 41, 59, 55, 51, 41, 48 (363 total): 306 type 0x7132 and 57 type 0x7133, each with a one-group header. Their internal layout differs from standalone type 0x7130; the standalone geometry assertions must not be applied to them. The verifier checks and repacks container directory and member headers only; bodies remain opaque.

## SCC metadata

Two same-name occurrences of lengths 2,640 and 5,168; common 0x00011234 first word, 32-byte header and 163/321 16-byte records (484 total); first words distinct within each occurrence. Filename suggests source-control metadata; individual field meanings are unverified. Repack as typed words without claiming semantic decoding.

## Reproduce

Run with Python assertions enabled from the repository root:

```
python tools/mod3d_archive_audit.py /path/to/MOD3D.BIG
```

Dependencies: existing `data_archive_audit.py`, `fe_psh_archive_audit.py`, and `caw_portable_audit.py`, in the same tools directory. All supported framing and texture streams are checked in memory. An equal full-file hash is structural evidence only: opaque model/arena bytes are retained, not independently synthesized. Native runtime and complete semantic model/arena round-trip are not verified.
