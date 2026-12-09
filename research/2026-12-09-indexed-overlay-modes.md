# Indexed overlay modes

Reopened supplied FLUFF.OVR and disassembled with clang mipsel and llvm-objdump, overlay base 0x800B1B20.

At 0x800EA1A4 the state machine loads object+0x18 and calls 0x800EB0FC with destination 0x801122A8, conditional on 0x80112288 nonzero. EB0FC takes signed arithmetic shift of image header word by 8, adds to image base, then adds 16 and copies 512 bytes via 0x80070580. Valid image block required; do not emulate invalid pointer behavior.

EB14C: signed halfword width/height at +4/+6, product count, source/destination pixels at +16. Copy source byte only if nonzero. EB198: same loop but copy only if both destination and source bytes nonzero. EB1F4: begins row traversal, source pointer starts at row end and decrements before each read; copy only if both bytes nonzero. Row loop continuation beyond EB248 needs further inspection before porting.

EA1BC calls EC100 with globals 0x80112264 and 0x8011226C; EA1D0 calls 80058820. These are next trace targets. No GPU upload coordinates established. No game bytes committed.
