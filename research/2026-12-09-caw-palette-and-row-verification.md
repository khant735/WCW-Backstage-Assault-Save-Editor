# CAW palette and texture row verification

All four supplied Jarrett CAW RAM/VRAM pairs were inspected. RAM offsets 0x112e58 and 0x113058 (512 bytes each) occur uniquely at even VRAM byte offsets 0x80400 and 0x80c00 respectively. The twelve LE32 pointers at RAM offset 0x113788 all equal 0x8013ec78 in each capture.

For each pair, compare 128-byte VRAM rows at word X=512 and 576, Y=258..511 against the entire 2 MiB RAM dump, excluding rows with <=8 distinct byte values. At X=512 only Y=463 matched (first RAM occurrence 1310792 decimal); at X=576 no rows matched. This is a first-occurrence byte search, not a proof of upload layout. A contiguous final indexed atlas cannot be inferred from these results. No game bytes are committed.

Next: trace the original upload and indexed remap routines; do not infer placement from packet UV bounds or assume a contiguous final atlas in RAM.
