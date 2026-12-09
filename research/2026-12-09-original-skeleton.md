# Original PS1 skeleton definition

Verified against SLUS_012.74 and five 2 MiB RAM captures (four Jarrett costumes and in-game).

- RAM 0x80088A00, executable file offset 0x79200, 324 bytes, identical across all five captures.
- 27 records, little endian, layout 4 unsigned bytes followed by 4 signed 16-bit values. Byte 2 is candidate mesh group, byte 3 parent record (255 root). Remaining meanings provisional.
- Descriptor at 0x80088F8C begins with pointers 0x800A6280, 0x80088A00, 0x80088B44, 0x80088B7C, 0x80088B60; next word 0x1B01.
- Components 1024 and 2048 suggest PS1 angular units; do not use as translation offsets without instruction-level confirmation.
- Root record: 1,0,26,255,0,-1024,0,0.
- Record 7: 1,10,4,4,1024,914,-688,0.
- Record 19: 1,20,7,1,2048,0,1024,0.
- Record 23: 1,23,19,1,0,2048,1024,0.

Original joint translation extraction and runtime CAT playback remain unverified.
