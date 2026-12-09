# BM object scale field
Directly inspected In-game-ram.bin, base 0x80000000. Aligned pointer searches for 0x801a5998 and 0x801b8898 each return one reference, at 0x801a58e0 and 0x801b87e0 respectively. Both enclosing structures start 0x28 bytes earlier, with word 0x424d and word 0xc0 at +4.

| Field | A | B |
|---|---|---|
| Object | 0x801a58b8 | 0x801b87b8 |
| Word +0x1c | 0x00000f8e | 0x100011c7 |
| Low halfword +0x1c | 3982 | 4551 |
| High halfword +0x1e | 0 | 4096 |
| Skeleton pointer +0x28 | 0x801a5998 | 0x801b8898 |
| Root matrix m11 | 3982 | 4551 |

The low halfword matches the effective root scale in both instances. The upper halfword differs; its semantics are unknown. The earlier 32-bit search missed B because of this. The unrelated 4551 word at 0x801e7830 is not needed to establish the matching object field. Static writer and original scale derivation remain unverified.
