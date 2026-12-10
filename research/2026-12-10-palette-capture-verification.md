 RAM/VRAM verification

Read all four supplied Jeff_Jarrett-*-CAW-ram.bin and corresponding -CAW.bin files. For each RAM offset 0x112e58, 0x113058, 0x113258, 0x113458, search exact 512-byte slice in VRAM. All primary banks occur uniquely at 0x80400 and 0x80c00 respectively. Secondary banks match those same offsets for Slapnuts, Yellow Shirt, Yellow Trunks; neither secondary bank occurs in nWo Jarrett VRAM. This validates captured palette placement, not reconstructed palette generation.

Reopened FLUFF.OVR 0x800ECB00..0x800ECC58 using clang mipsel and llvm-objdump. Confirms weighted 29/60/11 luminance /100, signed low byte a3 addition, unsigned <256 check otherwise 255, target RGB times scale /255. Only RGB bytes initialized before four-byte copy. Existing helper RGB arithmetic consistent with these instructions. Fourth byte remains unresolved. No pipeline integration or compile test performed in this pass.
