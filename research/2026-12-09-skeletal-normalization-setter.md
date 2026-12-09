# Skeletal normalization setter
Verified by disassembling In-game-ram.bin at 800B2C40–800B2D40 and 8004DADC–8004DB24.

- 800B2C98 sw v0,0x1d0(v1).
- 800B2C9C–800B2CAC reads global 80095EB4 and tests mask 0x20000000.
- If set, 800B2CBC loads normalization, 800B2CC0 calls 8006E880 with a1=0x8000, and 800B2CD0 stores result back. Operation of 8006E880 not yet verified.
- 800B2CDC loads a0 from object+0x234; 800B2CE0 loads a1 from object+0x1d0; 800B2CE4 calls 8004DADC.
- 8004DAE8 calls 800245C8, saving a1 in s0 in delay slot; 8004DAF0 stores s0 at resolved pointer v0+0x54.
- Companion getter 8004DB04 calls same resolver and reads +0x54 at 8004DB14.

This establishes a direct dataflow from source byte +0x12 normalization into a skeletal parameter. The resolver, readers of +0x54, conditional arithmetic and exact Q12 conversion remain to be verified. No renderer formula changes.
