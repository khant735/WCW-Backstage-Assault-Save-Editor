# USA arena, weapon and model cross-reference

Revision: PS1 SLUS-01274 (original disc, checked by SHA-256).
All values here come from static analysis of the user-supplied disc unless
explicitly identified as external context. No original meshes or textures
are included.

## Three animation styles, not three weapons

The 35 two-section CAT records describe the generic held-object motions. The
game resolves the actual object independently of the motion. The four-way
lookups at GAME.OVR 0x800E9E90–0x800E9EF7 are indexed by the signed byte at
wrestler runtime +0x1A5, set by 0x800D807C–0x800D8088 and
0x800D86FC–0x800D8704. That value comes from object runtime +0x20, initialized
from definition +0x06 by 0x800E653C–0x800E6548.

| Class | Animation style | Interactive definitions | Placed definitions | Distinct placed model IDs | Placement records |
|---:|---|---:|---:|---:|---:|
| 1 | Bat | 13 | 11 | 11 | 18 |
| 2 | Chair | 5 | 5 | 5 | 9 |
| 3 | Box | 42 | 36 | 34 | 72 |
| | Total | 60 | 52 | 50 | 99 |

Class 0 is the ordinary/unarmed lookup. For the other classes the direct
moves include 118/141/130 for pickup and 114/138/126 for drop respectively.
Chair class wall pickup uses Box move 127. These are shared motion styles,
NOT names of individual physical items. Definitions include alternate and
breakable states. 8 interactive nonzero-class definitions have no original
static placement; that may reflect state transitions, hidden spawns or unused
records. No claim is made that they are separately obtainable. 3 additional
nonzero-class definitions take the kind-1 initialization path and are retained
in the full object table, not counted as interactive weapons.

## Definitions, rooms and locations

- GAME.OVR 0x800EFC98: 170 definitions, 40 bytes each. +0x00 is the BSE model
  ID; +0x04 equals the definition index; +0x06 is the animation class;
  +0x0C controls the initialization path (1, 5, 6); +0x0E links another
  definition or 0xFFFF. +0x27 is a multiplier used at 0x800C172C–0x800C1748.
  Unknown fields remain raw. The interactive label means kind 5/6 initialization
  at 0x800E825C–0x800E82BC, not proof of successful pickup in every state.
- GAME.OVR 0x800F4D28: 7 arena descriptors at 16-byte stride. Code at
  0x800E1D18–0x800E1D28 indexes this table; 0x800E1FAC passes arena+1 to
  the level loader. The 14 rooms have BSE model IDs 237–250. Each room uses
  descriptor +0x10 count and +0x14 pointer; each placement is a 14-byte
  entry with object ID byte 0, signed position halfwords at +2/+4/+6, and
  three raw halfwords at +8/+0xA/+0xC. 0x800E80C4–0x800E8160 and
  0x800E8238–0x800E82E4 read these records. There are 306 placements
  representing 143 distinct definitions. Room indices are local and zero-based.
- All 30 nonzero door definition IDs from GAME.OVR 0x800E9F80 occur exactly
  once in the room table. Their existing destination and transition mask
  have been joined to exact arena, room and placement coordinates. The
  unclassified zero row is deliberately excluded. A separate persistent
  door bit is still not established. The destination room and two arrival
  positions now establish [15 physical doorway connections](DOORWAY_CONNECTIONS.md),
  8 between arenas and 7 within arenas. GAME IDs 4/5 differ from menu/save
  IDs 5/4 respectively; the source labels below follow the GAME order.

## BSE model directories

SLUS_012.74 function 0x800199E8 calls the level loader for level%d.bse
at 0x80019AAC–0x80019ABC. 0x80019830 relocates a directory at header +0x0C,
iterating 12-byte entries. 0x80019954 compares model IDs at entry +0 and
selects an unused entry. Runtime entry +2 is cleared after loading and
then reused as an allocation flag. On disc it is zero or a one-based
reference to an earlier base entry for the same ID; it is not a material ID.
+8 is the stored model offset, relocated by the loader. The geometry tags
are 0x00017132 (306 entries) and 0x00017133 (57 entries). These are not
the wrestler V3O tag 0x001A7130. Total: 363 BSE directory entries, 132
distinct numeric model IDs, including 151 references to base entries.
All 99 interactive nonzero-class placements have a model ID match in the
correct BSE. Directory order is not necessarily a one-to-one match with
room placement order. BSE span includes padding/other trailing data where
present, not a claim of exact isolated model length.

| Arena | BSE | Rooms | Placement entries |
|---|---|---:|---:|
| Truck | Level1.bse | 1 | 54 |
| Bathrooms | Level2.bse | 3 | 37 |
| Block | Level3.bse | 2 | 44 |
| Media Center | Level4.bse | 2 | 51 |
| Loading Bay | Level5.bse | 2 | 42 |
| Locker Rooms | Level6.bse | 2 | 43 |
| Parking Garage | Level7.bse | 2 | 35 |

Some ordinary placements lack a direct original BSE ID match (e.g. doors
or alternative scenery). Those are retained rather than substituting a
different geometry. Their allocation/variant path remains to be traced.

## Names and reward clues

PS1 FLUFF.OVR hints reference a briefcase (file offset 0x3434), chair
(0x345C), and television (0x34D4). Sink (0x3408), fire (0x34A0), table
(0x3564), and forklift (0x3940) are environmental or tagline clues, not
automatically portable weapons. There is also a weapon diversity statistics
label at 0x4584 and new-weapon-use messages at 0x7008 and 0x7028.
The original N64 manual's weapon section corroborates garbage cans,
baseball bats, cardboard boxes and hidden weapons; this is corroboration,
not PS1 ID mapping. A PS1 guide locates the briefcase and TV in the
Media Center's Green Room. The unlock condition and ID links still require
code tracing.

- [N64 manual](https://www.musee-des-jeux-video.com/fr/manual/Nintendo%2064/6413_us-WCW-Backstage-Assault.pdf#page=10)
- [PS1 guide](https://www.gamerevolution.com/guides/31746-wcw-backstage-assault-ps-cheats)

No exact physical item name, hidden object trigger, weapon reward or
persistent weapon bit is inferred from class, similar shape or unknown
field +0x0B. The names CSV is deliberately separate until those links are proven.

## Reproduce and inspect

From the repository root:

```sh
python tools/unlock_database.py /path/to/extracted/disc output
python tools/test_unlock_history.py output/WCW_Unlocks.sqlite
python tools/unlock_viewer.py output/WCW_Unlocks.sqlite output/WCW_Unlock_Viewer.html
```

DATA.BIG, GAME.OVR and FLUFF.OVR are mandatory; MOD3D.BIG enables the BSE
cross-reference. The full and minimal input configurations were tested.
The offline viewer now has weapon, room, model, placement and door tabs.
SQL views weapon_moves, weapon_placements and door_placements join the
original metadata to the existing move/arena/door tables. This is research
metadata, not a completed in-game weapon renderer or runtime unlocking test.
