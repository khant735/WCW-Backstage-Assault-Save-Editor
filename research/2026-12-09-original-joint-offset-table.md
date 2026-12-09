# Original joint offset table
Verified directly against SLUS_012.74 and In-game-ram.bin.
Executable file offset 0x7937C, RAM address 0x80088B7C, descriptor +0x0C. 26 consecutive little-endian signed int32 XYZ triples (312 bytes), byte-identical in both sources. Next bytes begin a different descriptor.
Table order inferred from matching measured parent-relative vectors (not yet verified by instruction trace):
group 1: 0,0,0
group 2: 13,0,0
group 7: 43,-50,-39
group 19: 43,-50,39
group 13: 51,0,0
group 25: 56,0,0
group 14: 50,0,0
group 4: 41,-4,-12
group 16: 41,-4,12
group 0: 56,0,0
group 9: 70,0,0
group 10: 34,0,1
group 5: 55,0,1
group 6: 40,0,1
group 12: 52,0,0
group 21: -70,0,0
group 22: -34,0,-1
group 17: -55,0,-1
group 18: -40,0,-1
group 24: -52,0,0
group 8: -140,0,0
group 3: -144,0,0
group 11: -44,0,0
group 20: 140,0,0
group 15: 144,0,0
group 23: 44,0,0
Root group 26 has no entry. Base matrices at RAM 0x800A6280 have zero translation in all 27 entries. Hierarchy bytes match executable 0x79200, descriptor bytes match 0x7978C. Runtime 24-byte records differ across wrestlers and are not this static table. Next verify index mapping by tracing descriptor +0x0C access and fixed-point composition before changing renderer.
