# Original SHPP lookup

Directly disassembled supplied FLUFF.OVR (base 0x800B1B20) and SLUS_012.74 (PS-X EXE load base 0x80010000, file header 0x800).

FLUFF 0x800E9BCC loads object+0x1c, sets index zero, and calls 0x8007134C with pointer advanced by 0x310 in the delay slot. Return pointer is stored at object+0x18 (0x800E9BE0); boolean nonzero returned at 0x800E9BF4.

SLUS 0x8007134C: count = LE32(base+8); unsigned index < count; return base + LE32(base+0x14+8*index), otherwise zero. Companion 0x80071374 copies the four-byte directory name from base+0x10+8*index to caller output, or zero if out of range. Neither routine performs GPU upload or remapping. Original routine has no file-length bounds; native implementation must retain bounds checks.

This establishes directory selection, not final texture placement. Next trace consumers of object+0x18 and the downstream association calls. No original game bytes committed.
