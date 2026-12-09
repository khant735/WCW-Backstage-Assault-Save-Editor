# Root scale components
Directly read In-game-ram.bin with struct.unpack_from('<9h2x3i', data, matrix_base + 26*32).

A at 0x1a7470 + 26*32: rotation [-3109,0,2487;0,3982,0;-2488,0,-3109], translation [369,315,452].
B at 0x1ba370 + 26*32: rotation [251,0,-4545;0,4551,0;4544,0,251], translation [-16,356,147].
Control blocks 0x1a5998 and 0x1b8898 contain signed words 315 and 356 at +0x3c, exactly matching root Y translation. Do not use this field as a scale parameter without writer verification.
Root vertical Q12 scale is directly observable as 3982 and 4551 respectively; these are effective runtime values, not necessarily original input parameters. CAT identity, frame, and scale writer remain unresolved.
