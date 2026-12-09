# Skeletal update dispatch
Source: In-game-ram.bin, disassembled with clang mipsel and llvm-objdump, offsets 0x4e140–0x4e2ff. JAL targets restored to RAM segment 0x80000000.

- 8004E194 calls 8004A8AC.
- 8004E1AC calls 8004D2C4 to obtain loop bound.
- 8004E21C resolves handle via 800245C8; result saved in s0.
- 8004E228 reads payload +0x50; if unequal to input a1, clears +0x4c at 8004E238.
- 8004E244 reads +0x69; if bit 0 set and first iteration, calls 800467D4 at 8004E258.
- 8004E274 calls 80049C80 with handle, original a1, original a2, zero, loop index and 1.
- On nonzero return, 8004E288 calls 80049894; 8004E290 stores original a1 at payload +0x50; 8004E294 calls 8004EEF4.
- First iteration optionally calls callback at payload +0x1c (8004E2C4).
- No direct +0x54 payload access in this dispatcher. Exact roles of callees remain unverified. Initial inspection of 80049C80–80049E7F finds resolver calls at 80049CBC and 80049CCC but no direct +0x54 payload load. Continue through full callee and other dispatch targets.
