# Wrestler attribute normalization
Source: In-game-ram.bin, directly disassembled little-endian MIPS words using clang and llvm-objdump.

800B2C5C loads source pointer from s1+0; 800B2C64 loads unsigned byte at source+0x12. Calls 800633E0 (integer to software float), 80063920 (float multiplication, second argument 0x47800000 = 65536.0), 80063160 (float to integer), then 8006E7C0 (signed fixed-point division, second argument 0x00480000 = 72 in Q16). Stores result at 800B2C98 to [s1+0x180]+0x1D0.

Evidence: 80063944 XORs sign bits, 8006396C/80 extract exponents/mantissas, 80063990 multiplies mantissa portions. 80063184 extracts exponent and 800631C4 masks mantissa. 8006E7D8 divu, 8006E7F0/F4 read remainder/quotient, 8006E7FC shifts quotient left 16, subsequent loop builds fractional bits. Approximate semantic expression for unsigned attribute n: Q16(n/72). Exact fractional rounding not yet exhaustively tested. Height in inches is a hypothesis, not verified. Destination +0x1D0 is not the previously observed Q12 field; trace its readers before connecting them. No renderer changes.
