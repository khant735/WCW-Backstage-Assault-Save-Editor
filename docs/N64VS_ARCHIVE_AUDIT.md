# N64VS.BIG — disc file 17 (PS1)

Status: **EXACT_PSH_RAW**.

Run the existing shared verifier, without modifications:
```sh
python tools/fe_psh_archive_audit.py /path/to/N64VS.BIG
```

## Results

- 37,604 physical bytes; BIGF logical length 37,603; directory end 67, first member offset 68; one zero alignment byte.
- Original and structurally reconstructed SHA-256: `ecafb125873466d6ad26c748f0079cffbb89c5a920af67eb4e4878560959e2c9`.
- Three SHPP containers, each with one image and the optional directory metadata. No RefPack streams, no new modes.

| Member | Offset | Bytes | Dimensions | Mode | Raw plane bytes |
|---|---:|---:|---|---|---:|
| crowd.psh | 68 | 34400 | 229x147 | 0x41 (8-bit) | 33824 |
| vs2.psh | 34468 | 2768 | 114x46 | 0x40 (4-bit) | 2672 |
| warp.psh | 37236 | 368 | 16x33 | 0x40 (4-bit) | 272 |

- Total 39,435 visible indices, 36,768 plane bytes, 193 full row-padding bytes and 26 terminal alignment bytes. Two-byte row stride and 16-byte terminal plane alignment hold for all three. Palette words and bounded padding retained.
- Existing Save Editor resource_children/big_entries inventory agrees with all three outer entries and three SHPP children (checked against the previously audited local source snapshot).
- Existing shared SHPP verifier succeeds with byte-for-byte equality, with no changes necessary. Filename alone does not establish native screen usage or N64 platform compatibility. Runtime references, placement and blending are not verified. No assets exported, rendered or committed.

Next disc file: POPUP.BIG.
