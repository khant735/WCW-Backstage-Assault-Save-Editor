# CAW palette bank mapping

Exact 512-byte searches of each paired Jeff Jarrett CAW RAM/VRAM capture (VRAM row stride 2048 bytes) yield:

| RAM address | VRAM word X | Y | CLUT |
|---|---:|---:|---|
| 0x80112E58 | 512 | 256 | 0x4020 |
| 0x80113058 | 512 | 257 | 0x4060 |

Both primary banks match uniquely in Slapnuts, Yellow Shirt, Yellow Trunks and nWo Jarrett. Secondary banks at 0x80113258 and 0x80113458 match the same respective destinations in the first three costumes but neither has an exact match anywhere in the nWo capture. Do not substitute secondary banks for primary banks. CLUT encoding is (Y << 6) | (X >> 4).

The 12 pointers at 0x80113788 all equal 0x8013EC78 in each of the four RAM captures; this is not a region-specific destination map in these snapshots.

Brightness table pointer at 0x8010FE44 resolves to 0x8012DEC0 in all four captures; SHA256 of the 256 bytes is 3cea15b1f509f810898f67f75f8a97d6e9abb7bbc41363d1d97d55f965a7031c.

Scope: CAW preview snapshots only. Texture pixel rectangles, in-match assignments and original upload code remain to be established. VRAM captures are validation inputs, not runtime dependencies.
