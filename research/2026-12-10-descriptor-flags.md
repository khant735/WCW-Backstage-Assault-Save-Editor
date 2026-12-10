# Descriptor flags

Inspected supplied FLUFF.OVR at the twelve descriptor offsets in pup_indexed_descriptors.hpp. Distinct flags: 0,1,2,3,4,5,6,7,128,129. Front logo 1, back logo 129; paired leg tattoos and kneepads 0/128; head pants 6, ripma0 7; ripsh0/1 2, ripsh2/3 3; unnamed arm slots 5; unnamed leg/feet slots 4. Do not infer dispatch solely from these patterns.

Disassembled 800EB1F4..800EB260 using clang mipsel and llvm-objdump. At EB224 source decrements even when destination zero (branch delay slot). EB248 advances destination every pixel. EB258 adds width in branch delay slot and EB20C adds width at row entry: together advance to end of next source row after previous reverse traversal. This confirms mirrored masked overlay row semantics. EB264 begins another image processing routine, not yet fully traced.

No GUI integration or compilation in this pass.
