# Skeleton runtime allocations

Source: In-game-ram.bin, little-endian MIPS words, RAM base 0x80000000.

- 8004DE64 loads joint count from runtime header +6.
- 8004DE6C–8004DE78 compute count * 24 in a1; allocation call 8006FFF8; result stored at header +0x34.
- 8004C170: 03e00008 (jr ra), delay slot 24020020 (li v0,32).
- 8004DE84–8004DEA4 allocate count * 32; pointer stored at header +0x20.
- 8004DEB4–8004DEDC initialize each 32-byte entry via 800465E0, passing base + index * 32.
- 800465E0 checks non-null a0 and calls 80043C74. It is a wrapper, not evidence of a joint translation calculation.
- 8004DF34–8004DF88 clear words +0,+4,+8,+12 of each 24-byte record.

27 joints imply 648 and 864 bytes respectively. The 32-byte stride alone does not establish that these records are PS1 matrices. Trace 80043C74 and later writers before assigning field semantics or replacing candidate joint offsets.
