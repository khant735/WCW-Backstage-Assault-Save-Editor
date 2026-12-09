# Runtime scale verification
Read original In-game-ram.bin, 27 little-endian 9h matrices at each of 0x1a7470 and 0x1ba370, stride 32. Divide by 4096 and compute singular values.

A root group 26: 0.97220461, 0.97216797, 0.97196047. All groups min/max 0.9683814008810956 / 0.972569559097849. Determinants 0.9139615762978793 to 0.9186447180982213.
B root group 26: 1.11131013, 1.11108398, 1.11106599. All groups min/max 1.1081723208248841 / 1.1121035660227814. Determinants 1.3677488324174192 to 1.3718986015155679.

Control blocks 0x1a5998 and 0x1b8898 both have descriptor 0x80088f8c and joint count 27. At +0x3c values are 315 and 356 respectively. These fields are not proven scale parameters; trace writers before assigning semantics. Root scaling is approximately uniform; no evidence here for independent axis scaling. Do not normalize matrices before vertex transformation. Instance identities and CAT frame association remain unresolved.
