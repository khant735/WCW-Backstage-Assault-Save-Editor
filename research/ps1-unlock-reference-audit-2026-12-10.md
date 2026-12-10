# PS1 unlock reference audit

Source: supplied GameFAQs HTML, compared with original SLUS_012.74, FLUFF.OVR and GAME.OVR using ASCII string scanning. This is not a verified flag map.

PS1 reported cheats (not N64):
- Hidden Grunts: R1 L1 R1 L1 Triangle Triangle
- Infinite Stamina: R1 R1 Triangle R1 R1 Triangle
- Strong Weapons / Indestructible Weapons: L1 R1 L1 R1 Square Square (duplicate source entries; handler not established).

PS1 reported unlocks: Jarrett nWo costume via Hardcore belt; Madusa via sink; Vince Russo via briefcase KO in Media Center; Norman Smiley via Big Wiggle taunt. Gauntlet wins 1–5 reportedly unlock Lance Storm, Lt. Loco, Daffney, General Rection and Bret Hart respectively.

Direct FLUFF.OVR ASCII evidence (file offsets):
- 0x7b4 nWo JARRETT
- 0x30d8 parking garage win hint
- 0x3130 media center win hint
- 0x3184 boiler room win hint
- 0x3408 sink damage hint
- 0x3434 briefcase KO hint
- 0x3534 wiggle hint
- 0x7610, 0x767c, 0x7734 unlock congratulations strings.

Using candidate overlay base 0x800b1b20, aligned LE32 references to the three arena hints occur at file offsets 0x51744, 0x51740, 0x5173c respectively. These are pointer-table candidates, not unlock flags. No aligned direct pointers found for the three congratulations strings. Next: trace consumers of the hint table and actual event/award handlers, then verify save persistence with controlled before/after captures. Do not assign save offsets from these strings alone.
