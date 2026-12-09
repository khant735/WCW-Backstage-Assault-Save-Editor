# CAW indexed pixel matches
Compared actual four Jarrett RAM/VRAM pairs. VRAM stride 2048 bytes, 8-bit texture X expressed in byte coordinates below.
- RAM offset 0x13ec88 (PS1 0x8013ec88), stride 64: all 64 rows of 64 bytes exactly match VRAM byte X1152, Y320..383 in every capture (4096 bytes per costume). This is B9 U0..63 V64..127.
- RAM offset 0x152818, stride 64: matches VRAM byte X1024, Y384..436 in Slapnuts, Yellow Trunks and nWo. Yellow Shirt matches Y408..436 at corresponding offset, not the entire range. This is B8 U0..63, partial V128..180. Do not assume full rectangle or same source pointer for every costume.
- Reconfirmed primary palette locations X512 words Y256/257 for all four; secondary palettes do not match in nWo.
- Recomputed SHA256 of RAM 0x12dec0..0x12dfbf in all four: 3cea15b1f509f810898f67f75f8a97d6e9abb7bbc41363d1d97d55f965a7031c.
These are byte comparisons, not proof of asset identity or original upload boundaries. No runtime dependence on dumps is intended.
