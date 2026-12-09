# Parent-relative offsets from original RAM
Source In-game-ram.bin. Read 27 MATRIX records at offsets 0x1a7470 and 0x1ba370, group-indexed. Static hierarchy at 0x88a00, parent record index mapped to group ID. Solve (parent matrix / 4096) * local = child translation - parent translation using full inverse.
Root singular values A approximately .972, B 1.111. Instance identities unverified.
Measured offsets (group: A; B), rounded to 2 decimals:
1: 0,0,0; 0,0,0
2: 13.21,-.11,0; 12.62,-.04,.69
13: 50.49,-.82,-.32; 50.44,.87,.04
25: 55.47,-.56,.19; 55.31,.69,.63
14: 49.82,-.78,-.11; 49.25,.03,.84
0: 55.71,-.73,-.23; 55.68,.19,.10
4: 40.80,-4.47,-12.17; 40.47,-3.51,-11.93
9: 69.86,.46,.08; 69.80,-.34,.55
10: 34.33,1.15,.88; 34.24,-.36,1.65
5: 54.71,.86,1.11; 55.30,-.21,1.31
6: 40.77,.63,.52; 40.13,-.02,1.55
12: 53.01,-.17,.13; 52.40,-.18,.69
16: 40.99,-4.26,12.11; 40.77,-3.86,12.43
21: -70.29,-1.23,.31; -70.14,0,-.58
22: -33.60,-1.22,-.70; -34.62,-.10,-1.07
17: -55.62,-.81,-1.14; -55.88,.14,-.77
18: -41.13,-.34,-.80; -39.89,.27,-.76
24: -52.47,-.50,.36; -52.07,.62,.67
7: 43.76,-50.58,-38.73; 42.67,-50.49,-38.43
8: -141.02,.75,-.38; -140.25,-.43,-.16
3: -143.96,.73,-.13; -144.46,-.23,-.39
11: -44.88,.10,-.05; -43.92,-.77,-.10
19: 43.92,-50.57,38.88; 42.78,-50.10,39.11
20: 140.27,-.38,-.08; 140.82,.28,-.14
15: 144.02,-.73,-.42; 144.80,.52,-.60
23: 44.41,.41,.25; 43.95,.79,-.51
These are measured effective offsets, not exact original integer constants. Do not silently replace original asset extraction with fitted values. Fixed-point rounding and pose-dependent translation may explain residuals.
