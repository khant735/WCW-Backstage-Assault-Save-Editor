# Masked palette adjustment

Direct disassembly of supplied FLUFF.OVR, base 0x800B1B20, using clang mipsel and llvm-objdump.

800EAFD0..800EB030: a0 destination palette, a1 source palette, a2 destination start (u8), a3 source start (u8), stack+0x10 count (u8), stack+0x14 mask pointer. For i=0..count-1, if mask[dst+i] != 0, dstPalette[dst+i]=srcPalette[src+i]. Forward order; no bounds checks in original. 800EB034 copies byte ranges unconditionally, 800EB07C copies nonzero source bytes only (both use u16 count).

800ECC5C..800ECF58 inspected: a0 palette, a1 start (u8), a2 count (u16), a3 packed target colour, stack+0x10 mask. First scans for nonzero mask; empty mask branches to 800ECFBC. Converts first masked RGB555 word to RGB bytes and bit15. Then sums 800EC658 luminance of each masked entry and divides by number of masked entries (not pixel frequency). Looks up average via pointer at 0x8010FE44, computes byte 128-lookup. Second loop processes each masked entry, calling 800ECB00 with source colour, target colour, signed adjustment and lookup byte, then 800EC748 with target high byte. Final packing after 800ECF58 and 800ECB00 internals remain to inspect. No GPU upload coordinates established. No original game bytes committed.
