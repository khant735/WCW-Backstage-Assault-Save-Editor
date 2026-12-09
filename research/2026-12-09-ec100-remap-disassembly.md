# EC100 indexed remapping

Reopened FLUFF.OVR and SLUS_012.74; disassembled using clang mipsel and llvm-objdump. Overlay base 0x800B1B20; EXE address minus 0x8000F800 gives file offset.

EC100 takes descriptor a0 and object a1. EC140 reads image object+0x18. EC144 initializes 256 signed map entries to -1. EC160 calls EB0D0 for palette pointer. EC174 reads descriptor+1; EC17C initializes output palette[0]=0x83e0, rest zero. EC1AC..EC1F8 loops inclusively through descriptor+2; 0x03e0/0x83e0 map to zero, otherwise map to low byte of current destination counter, increment counter, copy palette word. EC208..EC220 copies 256 words back. EC22C..EC278 promotes colours whose three RGB5 components are all <2 to 0x0421. EC27C..EC31C remaps each 256-byte mask from object+0x1c resource, mask count byte zero, masks starting +0x10, skipping map entries -1. EC33C..EC398 rewrites width*height image indices at +0x10 and counts resulting index frequencies. EC39C onward uses mask and histogram; not fully traced in this pass.

SLUS 0x80058820 loads t2=0xa0, jumps t2 with delay slot t1=0x19 (BIOS A0 function 19, abs). Not GPU upload. No atlas coordinates established. No original bytes committed.
