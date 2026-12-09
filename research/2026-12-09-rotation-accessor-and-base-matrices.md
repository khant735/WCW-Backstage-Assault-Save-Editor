# Rotation accessor and descriptor matrix initialization
Verified by disassembling In-game-ram.bin with clang mipsel and llvm-objdump.

- 800239DC checks nonzero input; 800239E8 returns with delay slot 800239EC `addiu v0,a0,12`. This is an address accessor, not a CAT decoder.
- 80023A7C setter checks both pointers; 80023A94–80023AB4 copies three halfwords from source offsets 0,2,4 to destination offsets 12,14,16.
- 8004E724 reads hierarchy record byte 3 (parent); if -1, 8004E734 loads skeleton+0x10 and calls accessor at 8004E738, then passes returned pointer to 80057860 at 8004E744. This is the root branch, not evidence of CAT channel mapping.
- 8004E768 reads hierarchy record byte 2 for matrix slot selection.
- 80048FE0 loads descriptor from skeleton+0; 80048FE8 reads signed count at descriptor+0x15. Loop 80048FFC–80049030 calls 80057860 with descriptor+4 pointer plus record index*12+4 as input, and descriptor+0 pointer plus record index*32 as output. Thus base rotation matrices are generated in descriptor record order from the three halfwords at record+4, +6, +8. Group mapping must be explicit when consuming these matrices in group-indexed native arrays.
- 8004EC5C and 8004ED34 also call accessor before 80057860, but these alone do not prove CAT channel semantics.

Next: verify record-order versus group-order matrix mapping against captured descriptor matrices and trace the CAT channel writer separately. No runtime changes in this note.
