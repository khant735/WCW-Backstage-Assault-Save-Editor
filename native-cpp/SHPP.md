# SHPP texture extraction

In Game Assets, open a PSH or embedded SHPP, then enter a texture by its four-byte directory label to preview or export it. Exporting the parent also writes all its textures. The numbered folder prefix distinguishes duplicate labels. The parent directory.bin includes the complete directory and anything preceding the first record.

Each recognised record has a PNG preview, metadata.json, image_header.bin and pixels.bin. The pixel plane retains the source row stride, trailing plane padding and packed indices (low nibble first for 4-bit). Indexed images include palette_header.bin and palette.pal with all little-endian PlayStation colour words intact. Direct 16-bit images have no palette. RefPack images also include the original pixels.refpack stream through the terminator and alignment.pad for the remaining bytes. Optional name_record.bin includes the full 16-byte suffix. Unknown records retain original.bin and an error in metadata.txt.

For an unchanged export, run shpp_test with one or more SHPP parent directories as arguments. It concatenates directory.bin and each record in ordinal order, verifies decoded planes against the original compressed streams, checks previews and compares the assembled result with the parent original.bin. Compressed records use pixels.refpack and alignment.pad instead of pixels.bin during assembly. Running without arguments tests synthetic fixtures. This verifies extraction, and does not recompress edited images.

## USA disc check

All 6,516 SHPP containers reached by the native resource walker across the non-audio BIG files matched the original bytes after reassembly. This includes repeated entries and 5,879 PUP wrappers. FE_SEC.BIG was opaque and is outside this coverage.

| Pixel depth | Raw | RefPack |
| --- | ---: | ---: |
| 4-bit indexed | 209 | 343 |
| 8-bit indexed | 6,024 | 1,694 |
| 16-bit direct | 29 | 0 |
