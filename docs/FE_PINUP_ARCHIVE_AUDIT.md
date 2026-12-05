# FE_PINUP.BIG round-trip audit (PS1)

Run the existing shared, read-only verifier against the locally held original:

```sh
python tools/fe_psh_archive_audit.py /path/to/FE_PINUP.BIG
```

## Verified round trip

- Physical bytes 1,469,748; BIGF logical bytes 1,469,746; directory end 914; first member offset 916. Two regenerated zero alignment bytes; all remaining members contiguous.
- Original and reconstructed SHA-256: `929e8259ad4ff940e0660e6550d13644eeee2c505cf3d959c13fdc726b3f03a0`.
- 60 SHPP archives, one 0xC1 (RefPack 8-bit indexed) image apiece. All 60 compressed streams independently re-encode identically. All 60 planes and palettes distinct.
- All images are 229x147; row stride 230 bytes, complete decoded payload 33,824 bytes (230*147=33,810 plus 14 terminal alignment bytes). All four trailing image-header u16 values are zero. All 60 contain eight-byte optional SHPP directory metadata.
- Totals: 2,019,780 visible pixel indices, 2,029,440 decoded plane bytes, 8,820 row padding bytes and 840 terminal plane alignment bytes. 452 post-RefPack alignment bytes, all zero. All container offsets and image lengths regenerated.
- Existing shared verifier passed without code changes.

## Portrait index cross-check

58 numeric filenames (0–58 except 2) plus femwire.psh and wire.psh. The numeric ID set exactly matches the numeric IDs in FE_MAIN.BIG/portrait.psh. IDs missing in both within 0–63: 2, 59, 60, 61, 62, 63. FE_MAIN portrait.psh additionally has WIRE, LOCF and LOCM records. This demonstrates matching numeric sets, not a mapping of the absent IDs to characters. No likeness or roster identity inferred from count alone.

Internal four-byte SHPP identifiers are not necessarily unique across the archive (four repeating tag groups). Preserve the outer filename and directory ordinal; do not use internal tag as a global unique identifier.

## Save Editor cross-check

Existing resource_children/big_entries and decode_refpack functions from the previously fetched Save Editor source enumerated 60 top-level entries, 60 image records, and matched 60 decoded byte streams and termination/alignment boundaries. Native VRAM uploads and actual on-screen blending have not been traced in this stage. No application modifications, rendered assets or original game binaries saved to the repositories.

Status: EXACT_PSH_REFPACK. Next disc file: FE_SEC.BIG.
