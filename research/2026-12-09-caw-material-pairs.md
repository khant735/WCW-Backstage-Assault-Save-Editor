# CAW material pairs
Four Jarrett CAW RAM captures scanned at 4-byte aligned offsets. Candidate packet filter: byte +7 is 0x34 or 0x3c, LE16 +14 is 0x4020 or 0x4060, LE16 +26 is 0xb8 or 0xb9. UV pairs at +12+12*j for 3 or 4 corners respectively. This is a heuristic scan, not a validated active packet list.

All four captures have identical candidate UV bounds:
| Page | CLUT | U min/max | V min/max |
|---|---|---|---|
| B8 | 4020 | 68–122 | 64–126 |
| B8 | 4060 | 0–127 | 16–243 |
| B9 | 4020 | 0–123 | 64–255 |
| B9 | 4060 | 16–62 | 66–126 |

Both pages are 8-bit indexed; base word X=512 and 576 respectively, Y=256. Observed U ranges fit two adjacent 128-pixel strips. Do not interpret UV bounds as upload rectangles. Material identity must include both page and CLUT. Active packet provenance, region-to-asset placement and in-match mapping remain unverified.

Primary RAM palette bytes at 0x80112e58 and 0x80113058 were independently matched again to VRAM X512 Y256 and Y257 in all four captures. In-game RAM does not retain these same CAW banks (all four tested offsets matched the same VRAM byte sequence), so do not reuse CAW RAM offsets as in-match palette sources.
