# Original matrix initialization

Direct inspection of In-game-ram.bin, base 0x80000000.

80043C84: 0C01038A jal 80040E28; delay slot 24050020 sets a1=32.
80040E28–80040E48 clears 32 bytes via word stores (AC800000), then returns.
80043C90: 24041000 sets a0=4096.
80043C94: A6040000 stores halfword at s0.
80043C98–80043CA4 repeat three times, incrementing s0 by 8 in branch delay slot.

Thus initializer produces Q12 identity at offsets 0,8,16, with all other bytes zero. The 32-byte allocation initialized via 800465E0 is a PS1 MATRIX-compatible structure: nine signed halfwords, padding, three signed translation words. This verifies initialization, not later joint translation calculation. The 24-byte allocation remains unresolved.
