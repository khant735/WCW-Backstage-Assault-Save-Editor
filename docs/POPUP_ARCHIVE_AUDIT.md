# POPUP.BIG — disc file 18 (PS1)

Status: **EXACT_PSH_RAW**.

Run the existing shared read-only verifier:
```sh
python tools/fe_psh_archive_audit.py /path/to/POPUP.BIG
```

## Results

- Physical length 12,088 bytes, BIGF logical length 12,085 bytes.
- Directory end 357; first member at 360; three zero alignment bytes. All subsequent members are contiguous.
- Original and reconstructed SHA-256: `effd69ee55cc006f1e9e6a346d9163801912b9c7d7fe8a3c959ab8058b2418b8`.
- 18 SHPP containers with one image record each; 13 mode 0x41 (8-bit indexed), five mode 0x40 (4-bit indexed). No RefPack streams.
- 5,147 visible indices, 3,784 raw plane bytes including 123 full row-padding bytes and 34 terminal alignment bytes. Nine SHPP containers omit the optional metadata, nine retain it.
- Five raw planes require the already supported eight-byte-only terminal alignment: he_l1.psh, he_r1.psh, he_r2.psh, he_sel.psh, he_start.psh. Three have the established 0x70 palette name extension: he_circ.psh, he_sqr.psh, he_tri.psh.

## Member inventory

| File | Offset | Size | Dimensions | Mode |
|---|---:|---:|---|---|
| he_circ.psh | 360 | 768 | 15x11 | 0x41 |
| he_dwn.psh | 1128 | 696 | 13x9 | 0x41 |
| he_l1.psh | 1824 | 768 | 22x9 | 0x41 |
| he_left.psh | 2592 | 696 | 13x9 | 0x41 |
| he_r1.psh | 3288 | 784 | 23x9 | 0x41 |
| he_r2.psh | 4072 | 768 | 21x9 | 0x41 |
| he_rit.psh | 4840 | 696 | 13x9 | 0x41 |
| he_sel.psh | 5536 | 768 | 21x9 | 0x41 |
| he_sqr.psh | 6304 | 768 | 15x11 | 0x41 |
| he_start.psh | 7072 | 752 | 20x9 | 0x41 |
| he_tri.psh | 7824 | 768 | 15x11 | 0x41 |
| he_up.psh | 8592 | 696 | 13x9 | 0x41 |
| he_x.psh | 9288 | 752 | 15x11 | 0x41 |
| popback.psh | 10040 | 224 | 16x16 | 0x40 |
| popcorn.psh | 10264 | 128 | 8x6 | 0x40 |
| popmid.psh | 10392 | 288 | 64x6 | 0x40 |
| popside.psh | 10680 | 128 | 8x6 | 0x40 |
| curv.psh | 10808 | 1280 | 145x16 | 0x40 |

## Cross-check and limitations

The existing Save Editor resource_children/big_entries functions, tested from the earlier audited local source snapshot without launching the UI, return all 18 outer entries and 18 SHPP children. The shared verifier's source blob matches both repositories and requires no changes. All headers, image planes, palette records and bounded padding pass the exact in-memory test. Names suggest controller help and popup UI components, but native placement, use and blending remain unverified. No original assets exported, rendered or committed.

Next disc file: SLUS_012.74.
