# FE_MAIN.BIG round-trip audit (PS1)

Run against a locally held original archive:

```sh
python tools/fe_psh_archive_audit.py /path/to/FE_MAIN.BIG
```

This is a read-only in-memory format verifier; no image assets or game binaries are distributed.

## Archive result

- File: 365,500 physical bytes, BIGF logical length 365,497, directory end 1,817, first member offset 1,820. Three zero alignment bytes; all members otherwise contiguous.
- Original and reconstructed SHA-256: `8b6f0b2a9a652822ed3530dfe34297d19972d2afa82b154b7a640c19673f66df`.
- 101 PSH/SHPP members; 194 image blocks. All members match independently and full BIGF directory offsets are regenerated.
- 186 distinct compressed streams across 187 occurrences; seven additional repeated image IDs within individual containers. portrait.psh has 61 entries with distinct IDs (not a 64-entry roster claim).
- Modes: seven 0x40 (raw four-bit); 69 0xC0 (RefPack four-bit); 118 0xC1 (RefPack eight-bit). All 187 compressed streams independently re-encoded identically using the existing compressor; no copied compressed commands.
- 402,832 decoded plane bytes, including 503,999 actual pixel indices (one nibble per four-bit index), 1,571 whole-byte row padding bytes, and 674 terminal plane alignment bytes. Odd-width four-bit rows may additionally have an unused high nibble.
- 1,423 bytes of post-RefPack alignment preserved, including 20 compressed blocks with nonzero residual bytes. These are outside the independently decoded and encoded stream; do not replace with zero if byte identity is required.

## SHPP framing

Little-endian 16-byte header: magic SHPP, file size, image count and GIMX marker. Directory is count entries of four-byte IDs and absolute u32 offsets. 98 containers have an eight-byte optional metadata marker after the directory; three do not. Regenerate offsets using record sizes, retain directory order and repeated IDs.

Image header is 16 bytes (<I6H): low byte of initial u32 is image mode, high 24 bits are total image-block length including header but excluding palette. Two u16 dimensions follow, then four preserved u16 fields; these extra fields have not all been assigned runtime semantics. All image-block lengths are multiples of 16.

The payload is raw for 0x40 and starts with 10 FB for 0xC0/0xC1. To reconstruct:
- Compute row bytes = ceil(width * bpp / 8); stride = align(row bytes, 2).
- The complete decoded payload length = align(stride * height, 16), verified for all 194 blocks. Four-bit indices are decoded low nibble first; eight-bit indices are individual bytes. Preserve unused row components and terminal alignment for exactness.
- Encode the complete reconstructed plane with the existing RefPack encoder when compressed. Align to 16 bytes, retaining the bounded original alignment residue (0–15 bytes).
- Palette begins at the image block's declared end. Header layout <I6H, values (0x23, number of colors, 1, number of colors, 0, 0, 0x00F0); followed by 16 or 256 little-endian u16 palette words. Entire palette including high/STP bit is retained. GPU blending semantics are outside this audit.

The padded row and terminal-length rule corroborates prior graphics research; treating the payload as width*height without a row stride is incorrect for odd/nonaligned widths. This audit does not generate any rendered image or patch the viewer.

## Cross-checks

The existing Save Editor functions resource_children and decode_refpack were tested directly from the source snapshot previously fetched from its repository. They enumerate all 101 BIGF members and 194 SHPP image records; independently match all 187 decoded planes and the exact encoded stream lengths. No app change was needed for those structural/RefPack functions. The PSH verifier also passes the three raw icon blocks from the preceding DATA.BIG audit.

Both repositories already contain the original RefPack reference verifier. This stage reuses it, rather than introducing a second incompatible compressor. Native loader/VRAM upload execution has not been traced for these front-end images during this stage; metadata, alignment residue and GPU semantics are not claimed to be fully understood.

Status: EXACT_PSH_REFPACK. Next disc member: FE_ONCE.BIG.
