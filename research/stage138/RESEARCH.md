# Stage 138 — Category resource structure

Original DATA.BIG BIGF directory contains 33 numbered category CAT files across all 13 families referenced by Stage 137. Each CAT starts with a little-endian uint32 record count, then count uint32 offsets relative to the end of the offset table. Each record starts with uint32 motion ID and uint32 payload length. Every record boundary matches payload length + 8.

| Family | Records | Descriptor selector +09 |
|---|---:|---|
| GRP2GRP | 130 | 1 |
| TAUNT | 47 | 19 |
| URG | 44 | 8 |
| USOBS | 40 | 10 |
| USOFS | 32 | 9 |
| USOLT | 28 | 17 |
| USOR | 26 | 6 |
| USOS | 18 | 2 (10), 3 (8) |
| UROS | 10 | 5 |
| USOSIT | 10 | 11 |
| USTBOD | 10 | 13 |
| CROUCH | 7 | 22 |
| USTBOU | 6 | 12 |

All 408 records join to Stage 135 descriptor IDs; 406 distinct IDs, range 67–556. IDs 79 and 80 (Monkey Flip and its - D counterpart) occur in both USOLT0 and USOLT1. All raw descriptor classifications agree with the Stage 137 filters. This does not establish that every record is selectable: paired defender records exist (e.g. Ankle Lock 148, partner 149, flag +19 = 1 on 149). Next: trace menu exclusion and slot/button assignment before enabling individual editing. No save editor changes.
