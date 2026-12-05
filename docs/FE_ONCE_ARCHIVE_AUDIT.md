# FE_ONCE.BIG round-trip audit (PS1)

Run the shared, read-only FE verifier:

```sh
python tools/fe_psh_archive_audit.py /path/to/FE_ONCE.BIG
```

## Verified result

- Physical bytes: 350,424; BIGF logical bytes: 350,421; directory end: 893; first member offset: 896. Three zero alignment bytes; subsequent members contiguous.
- Original and reconstructed SHA-256: `351a479db3c2db2749a12c768cd8bf2c86eaf18c0f91d7eeef569377b5dbdf12`.
- 48 SHPP containers, 66 image records (37 raw 0x40 four-bit, 26 raw 0x41 eight-bit, 3 raw 0x42 direct 16-bit). No RefPack compression in these image blocks.
- 384,107 visible pixel indices or direct-color words; 331,320 plane bytes, including 828 whole-byte row padding bytes and 240 terminal alignment bytes. All packed nibbles, raw bytes, direct-color words, palette words, metadata and bounded padding reconstructed. All 48 containers and whole BIGF match exactly.
- Ten SHPP containers omit the optional eight-byte directory trailer; 38 include it. One repeated image identifier within header.psh is preserved by occurrence and directory order.

## New SHPP cases

The 0x40 raw indexed mode follows the previously verified two-byte row stride and 16-byte total plane alignment. 0x41 raw eight-bit images also use two-byte rows. Five 0x41 controller-help images have lengths matching only eight-byte final alignment: he_l1.psh, he_r1.psh, he_r2.psh, he_sel.psh and he_start.psh. The remaining sizes match 16-byte alignment (which may also satisfy eight-byte alignment). Do not blindly round all raw image sizes up to 16 bytes.

Three 0x42 images in spin.psh have width 44, height 28, zero high-24-bit length field, no palette, and exactly 2,464 payload bytes after the 16-byte header. Each payload is 1,232 little-endian u16 direct-color samples, tested by unpacking and repacking; observed values are within the 15-bit color range. Actual GPU channel and transparency behavior has not been runtime traced for these records.

Three controller-help palettes use initial packed word 0x00021023 rather than 0x23, encoding type 0x23 and length 528. They contain the ordinary 16-byte palette header and 256 u16 words, followed by a 16-byte record (u32 value 0x70, 12-byte NUL-padded name). Tag-length relationship and suffix bounds validated; native metadata semantics remain unknown. Three raw indexed images in spin8bit.psh use zero instead of 0x00F0 in the final palette header field.

## Cross-checks and regression

The existing Save Editor resource_children and big_entries functions enumerate 48 BIGF entries and 66 SHPP image records. Existing ordinal browse/extraction naming preserves repeated IDs. No application changes made; these are structural checks, not a claim that the image preview or native VRAM renderer handles every variant.

Extended tools/fe_psh_archive_audit.py in both repositories instead of introducing a competing verifier. Regression: FE_MAIN.BIG still matches its original SHA-256 and all 187 RefPack streams, and all three DATA.BIG raw icon blocks pass. No rendered assets written or game assets uploaded.

Status EXACT_PSH_RAW. Next file: FE_PINUP.BIG.
