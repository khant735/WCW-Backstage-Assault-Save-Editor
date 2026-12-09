# Archive handle identities
Read mounted original BIGF files and four Jarrett CAW RAM captures. LE32 pointers at RAM offsets 0x11229c, 0x1124c0, 0x1124a8.
First 64 bytes at handle 0x8011229c match CAW_DATA.BIG offset 0x78 (skint_01.big) in all four captures.
Handle 0x801124c0 points to 0x801725e0 in all four; first 64 bytes match COSTUMES.BIG nested archive offsets:
- Yellow Trunks: 0x2939a8 costu300.big
- Slapnuts: 0x296ca0 costu301.big
- Yellow Shirt: 0x29bd50 costu302.big
- nWo Jarrett: 0x2a0cf0 costu303.big
Handle 0x801124a8 points to 0x801430d8 in all four. LE32 count 1622 followed by 16-byte records: 8-byte basename without extension, LE32 stored offset, LE32 stored size. Parsed original CAW_PSX.BIG directory and compared all 1622 records in original order, case insensitive basename, exact offsets and sizes: 1622/1622 matches per capture, 6488/6488 total.
This identifies handles but does not independently establish branch conditions or whether all lookup paths are attempted for every layer. No native code or build changes.