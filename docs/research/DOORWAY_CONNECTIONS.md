# SLUS-01274 doorway connections

Static trace of the original USA disc. The 30 nonzero door IDs are 30
placed door sides, not 30 separate physical connections. There are 15
distinct reciprocal room routes: 8 between arenas and 7 within arenas.
The original zero lookup row is unclassified and is excluded.

## Independent evidence

GAME.OVR stores parallel arrays, indexed by the 31-row door lookup:

| Address | Entry size | Interpretation |
|---|---:|---|
| 0x800E9F80 | 2 | Source door definition ID |
| 0x800E9FC0 | 2 | Raw linked ID (retained even when inconsistent) |
| 0x800EA000 | 8 | Two wrestler arrival X/Z pairs, four signed halfwords |
| 0x800EA0F8 | 1 | Destination room index |
| 0x800EA118 | 1 | Signed destination GAME arena: -1 = current arena |

0x800CB130 searches the source IDs and reads the destination room and
arena. 0x800CB19C–0x800CB2B0 performs the parallel lookups and stores
the destination room and raw link in transition state. A nonnegative
arena takes the external level-load branch 0x800CB2B4–0x800CB414.
For -1, the same arena remains loaded. Both paths end at 0x800CB468
calling 0x800E24FC with the destination room; the callee stores the
new room at +0x07 (0x800E2568). Thus -1 does not mean an unused door.

0x800CB75C–0x800CB794 uses the saved door row index to invoke
0x800B4A74, which indexes 0x800EA000 at stride 8. It writes the two
X/Z arrival positions directly to the wrestlers (0x800B4A9C–0x800B4AB4,
0x800B4B48–0x800B4B60). Ordinary door object placement coordinates are
converted to the wrestler/world units with 16.16 fixed-point multiply
by 8 in 0x800E74F0–0x800E7544; SLUS 0x8006E880 performs the fixed-point
multiply.

Algorithm: for each of the 30 placed sides, resolve the destination
arena and room. Select the only door side in that room whose destination
is the source room. Verify independent spatial evidence by comparing
the midpoint of its two arrival positions with the scaled X/Z of
every door in the destination room. All 30 unique reverse routes are
also the nearest door to their spawn midpoint (no tie). All reverse
routes are mutual, partitioning the 30 sides into 15 pairs.

This resolves the previous misleading raw link-only result. The raw
link matches the route/spawn partner for 23 sides. Seven entries
(rows 23–29, source IDs 125, 150, 151, 152, 153, 32, 106) disagree.
For example 152's raw link points to itself, but its destination room
and arrival coordinates identify 151. No original bytes are patched;
the corrected pair is a separate field, not an assertion that the
raw table causes a gameplay defect.

## Arena ID correction

GAME.OVR 0x800EA418 is the indexed array of loading-screen name pointers;
0x800CB300–0x800CB310 uses the raw destination arena as that index.
The two numbered orders are distinct. FLUFF's arena labels at
0x800B9238 use save/menu IDs. The level loader at 0x800E1FAC uses GAME
arena +1. In particular, previous CSV source arena labels for Level5
and Level6 were transposed. This update corrects all arena, model,
room, placement and weapon cross-references. It does not change save bits.

| Arena | GAME ID | Menu/save ID | BSE |
|---|---:|---:|---|
| Truck Arena | 0 | 0 | Level1.bse |
| Bathrooms | 1 | 1 | Level2.bse |
| Block | 2 | 2 | Level3.bse |
| Media Center | 3 | 3 | Level4.bse |
| Loading Bay | 4 | 5 | Level5.bse |
| Locker Rooms | 5 | 4 | Level6.bse |
| Parking Garage | 6 | 6 | Level7.bse |

## Unlock conditions

There are 16 directional between-arena lock checks. GAME
0x800D5770–0x800D57B4 converts raw indices 4/5 to the menu order and
tests the destination bit at RAM 0x80095E3C. This is an arena lock, not
a distinct door unlock. For the 14 same-arena directions the signed
destination is -1, and the variable shift of the zero-extended
16-bit mask by 31 yields zero. There is no destination arena bit in
these cases; other conditions may still prevent passage. Independent
persistent door locks and conditional passage rules are not established.

The database contains the full 31-row raw lookup in doors.csv,
the 30 placed sides in door_placements.csv, and the 15 physical
connections in doorways.csv. Each connection has two directional
runtime masks (where applicable). Coordinates and room indices
are game data, not user-assigned room names. Raw link values and
the seven mismatches are retained. Both full-disc and minimal
database builds pass the extended tests. Live traversal has not
been tested in this pass.
