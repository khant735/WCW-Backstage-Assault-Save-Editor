# FONTS.BIG round-trip audit (PS1)

Read-only in-memory verification against the original locally held archive:

```sh
python tools/fonts_archive_audit.py /path/to/FONTS.BIG
```

## Verified results

- Physical and BIGF logical size 13,244 bytes; directory end and first member offset 92. Four contiguous members; no top-level padding.
- Original and reconstructed SHA-256: `5f23efe600ec23e76a61e87b1ff06480c68177d1e761dc797795f6f58117f1fd`.
- All four members use FNTP, not SHPP. No embedded compressed streams or palettes identified; 10,640 raw packed plane bytes (21,280 indices).
- 209 eleven-byte glyph records, all distinct codes within each font and all rectangles in bounds.

| File | Stored bytes | FNTP logical bytes | Glyphs | Atlas | Glyph-table padding |
|---|---:|---:|---:|---|---:|
| Courier8.pfn | 4560 | 4560 | 96 | 256x27 | 0 |
| fc7bi.pfn | 6992 | 6992 | 96 | 256x46 | 0 |
| Royko10n.pfn | 1072 | 1065 | 11 | 128x14 | 7 |
| tom.pfn | 528 | 514 | 6 | 80x10 | 14 |

## FNTP format

Little-endian 32-byte header, layout <4sI6H3I: FNTP magic, logical length, u16 version (101), u16 glyph count, four preserved u16 fields, u32 glyph offset (32), u32 zero field, u32 texture offset. Logical length excludes the glyph-table alignment bytes, unlike the actual stored length.

Glyph records have layout <HBBHHbbb: character code, width, height, x/y atlas coordinates, three signed metric candidates. The code order and rectangle sizes are independently checked. The final three signed bytes and additional header fields are preserved without assigning unverified baseline/advance semantics. The next offset is aligned up to 16 with bytes 0xAD; the two shorter glyph tables have exactly 7 and 14 such bytes.

Texture is a 16-byte SHPP-style image header (<I6H), first word 0x40 (upper length bits zero), width, height, and four remaining u16 fields. Raw 4-bit packed rows immediately follow; width divisible by four, exact width*height/2 payload bytes, no trailing palette. Nibbles unpacked and re-packed; actual palette/VRAM upload and native metric semantics unverified. Do not presume the final two header words are confirmed VRAM coordinates solely from their ranges.

## Cross-check and tracker

The existing Save Editor directory parser returns four outer entries but has no FNTP internal-directory handler. This audit adds a standalone verifier, not a viewer change. No glyph images, font files or other game assets distributed. Native font consumer not located during this stage; no semantic rendering/runtime claim.

Status EXACT_FNTP_RAW. Next file: GAME.OVR.
