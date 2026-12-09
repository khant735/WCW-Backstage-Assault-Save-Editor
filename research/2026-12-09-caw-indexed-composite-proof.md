# Indexed composite proof

All four Jarrett CAW RAM captures contain valid SHPP 64x64 images at 0x8014B780 and 0x8014DCF8. Pixel data begins at header+48. Base pixel SHA256 b09d4897ecbb6116e3741a2f9b3519b9ce401c7dcb2051f064c34958ee2547fa; overlay pixel SHA256 550e42fc220ff6392d63db752c151664d48b52d2290510401ce41c0b59f73228. Both hashes identical across all four captures.

For each pixel, output = overlay index if nonzero, otherwise base index. This reproduces all 4096 bytes at 0x8013EC88 and all 4096 VRAM bytes at byte X1152, Y320..383 (B9 U0..63 V64..127) in each capture. Overlay palette entry zero is 0x83E0 in Slapnuts. This proves this particular composite, not a universal transparency rule. Asset filenames and region identity remain unresolved. CAW_DATA.BIG, CAW_PSX.BIG and COSTUMES.BIG are not mounted in the current runtime; DATA.BIG contains no contiguous exact composite match.
