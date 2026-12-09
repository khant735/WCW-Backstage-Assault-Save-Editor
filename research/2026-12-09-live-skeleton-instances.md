# Live skeleton instances

Direct scan of In-game-ram.bin (2 MiB), aligned words matching descriptor 0x80088F8C and u16 joint count 27 at +6.

| Control | MATRIX array +0x20 | 24-byte array +0x34 |
|---|---|---|
| 0x801A5998 | 0x801A7470 | 0x801A71D8 |
| 0x801B8898 | 0x801BA370 | 0x801BA0D8 |

Control allocation 108 bytes at 8004DDD0, descriptor stored at +0 at 8004DFA0. Each matrix decoded as little endian 9h, 2 padding bytes, 3i. Both arrays contain 27 populated records. Instance identity not yet established. Root candidate group 26 translations A=(369,315,452), B=(-16,356,147). Group 0 translations A=(306,501,404), B=(-15,567,240). Matrix values exceed 4096 in B, so do not assume orthonormal rotations or transpose-only inverse. Runtime world translations are not static joint offsets. Next: recover parent-relative translations accounting for scaling, verify group order and compare 24-byte records.
