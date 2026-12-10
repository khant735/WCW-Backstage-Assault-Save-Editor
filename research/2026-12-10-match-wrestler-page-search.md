# Gameplay wrestler page search

Read In-game-ram.bin and In-game-vram.bin locally. For word X=512,576,640,704 and Y=260..511, search first 64 bytes of each VRAM row in RAM, excluding samples with fewer than nine distinct bytes. Require unique exact occurrence. All four pages yielded zero unique matches. This does not exclude shorter, shifted, transformed or nonunique matches.

Read 108 bytes at RAM offsets 0x1a5998 and 0x1b8898. Both begin with pointer 0x80088f8c and word 0x001b004b. At +0x10 pointers are 0x801a57f8 and 0x801a7840; at +0x20 pointers are 0x801a7470 and 0x801ba370. At +0x60 pointers are 0x801c184c and 0x801c231c. These are candidates for further resource tracing; no texture identity established. No executable changes or original game bytes committed.
