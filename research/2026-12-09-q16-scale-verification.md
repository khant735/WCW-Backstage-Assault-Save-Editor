# Q16 skeletal scale verification
Directly reopened In-game-ram.bin and disassembled using clang mipsel and llvm-objdump.

Skeleton payloads 0x801A5998 and 0x801B8898: little-endian u32 at +0x54 = 0xF8E3 (63715) and 0x11C71 (72817). Right shift four yields 3982 and 4551, matching previously documented effective Q12 scales. This is a numerical match, not yet a trace of the actual conversion instruction.

8006E880 mult a0,a1; 8006E884 ori t2,zero,0x8000; mflo/mfhi; add rounding constant to low word, propagate carry, combine high/low shifted by 16. Semantics low 32 bits of floor((signed64(a)*b+32768)/65536). With b=0x8000 this halves with ties toward positive infinity.

800245C8 checks nonzero a0, otherwise break; 800245D4 lw v0,0x18(a0); returns. Setter 8004DAF0 sw s0,0x54(v0); getter 8004DB14 lw v0,0x54(v0). These instructions were directly verified in this turn.

Source attribute semantics and actual matrix conversion writer still require verification. No renderer changes.
