# WCW Backstage Assault · USA unlock database

**[Missing wrestler research, Mayhem comparison and verification results](ROSTER_RESEARCH.md)**

Download [WCW_Unlock_Viewer.html](WCW_Unlock_Viewer.html) using the GitHub download button and open the file locally in a modern browser with gzip DecompressionStream support. The viewer includes a compressed snapshot of the tables. It can inspect an extracted USA .sav offline, checking only its size and SC header. It never modifies the save. The database builder below regenerates SQLite and CSV files only.
Run `python tools/unlock_database.py /path/to/extracted/files output` from the repository root with Python 3.10+. Supply original DATA.BIG, FLUFF.OVR and GAME.OVR from SLUS-01274. The tool verifies file hashes, reads the repository's menu and preset tables, then creates WCW_Unlocks.sqlite and corresponding CSV files. No save or disc files are changed.

Offsets are hexadecimal byte positions in an extracted 16 KiB save. A set bit means locked for the named move, permanent arena and costume flags. Blank fields mean no mapping established here. The evidence is static disc analysis. Individual rewards have not all been reproduced in gameplay.

## Moves

FLUFF 0x800E18E0 maps move IDs to 16 entries at 0x8010EB30. The last five are zero and ID zero is excluded. 0x800E193C reads RAM 0x800934D8, 0x800E1B88 counts the first 11 and 0x800E1A68 scans for the first set bit, displays a notification and clears it. The call at 0x800DB948 is conditional. Preserve bits 3–7 at 0x291. The exact gameplay prerequisites remain under investigation.

DATA.BIG wrestler.pch contains 557 records at 0x9654, stride 28, with two string offsets into 0xD344. These include paired animations, base movement and a sentinel. Only 11 are in move_locks. FLUFF 0x800BD0D8 builds the display table and 0x800BD468 retrieves a name. Original record names may include category prefixes.

## Arena objects and weapon animation classes

[Detailed code trace and counts](../../docs/research/ARENA_WEAPON_OBJECTS.md).
Three held-object motion families are reused by 60 interactive definitions,
including 52 with static placements (99 placement records / 50 model IDs).
The full database now identifies all 170 object definitions, 306 placements,
14 rooms, and (with MOD3D.BIG) 363 BSE directory entries. The 30 nonzero
door IDs resolve to 15 physical doorway connections, with exact source and
destination rooms and two arrival positions per direction; no new save bits
are assumed. The offline viewer includes the new tables.

## Arenas and doors

FLUFF 0x800DF214 selects 0x292 or 0x42B under mode mask 0x00080000. The progress field 0x3BA is separate, with set bits recording progress at 0x800DF4E4. Reward masks come from three rows at 0x800B91C4. At 0x800DF730 the current bit is cleared in the permanent field only if included in that row. The alternate field is updated separately. Arena hints describe wins, without proving every mode grants the same result.

FLUFF 0x800BBEB0 builds the runtime mask. GAME 0x800CB130 reads IDs at 0x800E9F80 and signed destinations at 0x800EA118. 0x800CB294 uses the parallel link table at 0x800E9FC0. 0x800D5770–0x800D57B4 swaps destinations 4 and 5 and tests RAM 0x80095E3C. Sixteen sides have cross-arena destinations and use the destination arena mask. Fourteen sides use -1 for a same-arena room transition and do not have a separate destination mask. The zero ID is unclassified. A clear bit allows further checks. Independent persistent door flags remain unverified. [Doorway connections](../../docs/research/DOORWAY_CONNECTIONS.md) documents all 15 pairs, both arrival positions for each direction, and the seven raw linked-ID discrepancies. GAME arena IDs 4 and 5 correspond to Loading Bay (menu ID 5, Level5.bse) and Locker Rooms (menu ID 4, Level6.bse), respectively.

## Costumes and Create a Superstar

FLUFF 0x800DEE14 tests the internal ID bit and matches a zero-based slot in 0x8010EB04. The legacy WCW_costume_unlock_table.csv wrestler_id is this internal ID. Use roster_index for archive numbering. wrestler.pch record +0x1F6 maps between the two. The database keeps all 256 costumes and the 19 affected slots separately.

All menu strings in parts were checked against their original FLUFF pointers. Join parts to preset_links on group_id and menu_index, then costumes on roster_index and slot. A preset selection is evidence of use only. A zero count does not mean locked. Two length controls (groups 21 and 31) are excluded from the selector join. The 1,016 entries include NONE, placeholders and controls. No per-part bit has been established. No generic unknown bit is assigned to an item.


## Cross-referencing roster records

Use the original COSTUMES.BIG and MOD3D.BIG alongside the other three inputs to include texture occurrences and verify every normal runtime slot 0 model filename. To rebuild the viewer after regenerating the database, run `python tools/unlock_viewer.py output/WCW_Unlocks.sqlite output/WCW_Unlock_Viewer.html`. No disc or network connection is needed when using the finished HTML. Filter the Roster tab with several terms together, for example `stroke yellow trunks jj.cat`.

- `roster_index` is the 0–63 preset and costume archive row. `internal_id` is the character identifier loaded at FLUFF 0x800BEDF0 from wrestler.pch +0x1F6 into runtime +0x1A. FLUFF 0x800C29B8 resolves a row by that identifier. The paired checks at 0x800C7474 and 0x800C748C use it for both character and costume availability. Character locks start at 0x280. A mapped bit does not imply that the character starts locked or can earn a reward.
- Earlier versions indexed wrestler flags by roster row. These differ for 60 rows. Keep existing saves backed up. Previously edited bits cannot be attributed to an editor or gameplay from the final bytes alone.
- `move_fields` contains all 155 fields per row. Bytes +0x2A through +0x15D plus the separate halfword at +0x1EE reproduce all 64 moveset_presets.bin entries exactly. FLUFF copies these into runtime +0x1C and +0x150. The CAW locations are +0x36 and +0x16A. Two pairs have identical 310-byte payloads, giving 62 distinct presets. A preset does not establish an independent moveset unlock bit.
- `assigned_moves` joins populated fields to move records and the exact CAT ordinal. `moveset_summary` groups repeated fields. Of 221 distinct default IDs, 23 occur in only one preset. None belong to the 11 individual bonus IDs. Unassigned moves may be reactions, system actions, previews or other animation records.
- `move_links` preserves the four non-sentinel reference fields at +0x0E through +0x14 of each 28-byte record. `related_clips` checks both the wrestler archive and BASE.cat. These links include reactions. The exact role of each field is unverified. CAT presence alone does not establish timing support, menu availability or synchronized two-character playback.
- `outfit_parts` joins appearance selections to menu entries. `texture_users` links each original costume PUP occurrence to a SHA-256 of its stored bytes. Identical files can have different recolouring. Model filenames assume normal slot 0 without body cheats. The original palette selector names the source PAL.
- `media_ids.csv` matches numeric portrait labels in FE_MAIN.BIG/portrait.psh and numbered XA filenames in the USA FMV and FMV1 directories by internal ID. The 58 numbered portraits exclude WIRE, LOCF and LOCM. The 47 XA matches are filename candidates only. No video content identity is asserted.

Example queries

```sql
SELECT * FROM moveset_summary WHERE wrestler='JEFF JARRETT';
SELECT * FROM related_clips WHERE move_id=266;
SELECT * FROM outfit_parts WHERE wrestler='STING' AND slot=3;
SELECT * FROM texture_users WHERE texture='pants107.pup' COLLATE NOCASE;
```

## Personas, placeholders and possible cut content

Open **Personas & templates** and search for Surfer Sting, The Wall, Skye, Hollywood Hogan or Warlock. The 256 rows represent four outfits each for 58 named roster entries and six custom templates. Slots start at zero. The two name pointers in each 508-byte wrestler.pch record can refer to different names. For example, THE WALL and AWOL share row 60. Custom F uses ID 2 and bt.cat. Booker T. uses bx.cat.

- `identities` stores the original labels, three-byte code, record offset and outfit pointer address. Persona and faction categories are editorial search aids. `persona_outfits` keeps the character and costume bits separate. `persona_moves` repeats the parent's default assignments for each slot. Count distinct roster indices when measuring move usage.
- `other_names` separates 62 nickname entries, 48 resource keys, GENERIC and ten default scores. The score records begin at FLUFF.OVR file offset 0x6A08 and have stride 28. Comparing byte 26 against roster IDs gives possible matches only. BIG MAC is a score label. IDS_NAME numbers have no established roster meaning.
- `media_index` includes WIRE, LOCF, LOCM, femwire.psh, wire.psh and all 11 CAW_test.psh textures. Unassigned graphics have no numerical roster match. The test filename does not prove that the asset was abandoned.
- Search **CAW parts** for “No preset selection” to see 473 selectors absent from the 256 default outfits. Four length controls are tracked separately. CAW availability remains possible. The UNKNOWN face is selected by La Parka in every slot.
- `caw_files` lists 1,622 PUPs. Family and hexadecimal selector matches are candidates. `caw_texture_users` checks SHA-256 of stored bytes across archives. Repacking or recolouring can affect this comparison. CHAVO TRUNKS is selector 77 in group 28. Neither candidate file has a byte-identical costume layer.
- `identity_leads` starts with the RECOMP research/recovered-text/WCW_Roster_Changes.txt comparison list and adds search hypotheses. Codes such as BENOIA can be reused. Only the codes, labels, default assignments and CAT locations are direct observations. ASCII searches use contiguous case-insensitive names and aliases of at least three characters and report the first hit per input and term. Missing strings cannot rule out compressed, abbreviated or renamed content. `unlisted_clips` isolates three CAT records outside IDs 0–556. All three match the payloads of existing taunts. No extra character, unlock flag or selectable moveset is inferred.

To reproduce the complete snapshot include CAW_DATA.BIG, FE_MAIN.BIG, FE_PINUP.BIG, MOD3D.BIG, COSTUMES.BIG, CAW_PSX.BIG and SLUS_012.74 alongside the three required inputs. Run the database builder, then `python tools/unlock_viewer.py output/WCW_Unlocks.sqlite output/WCW_Unlock_Viewer.html`. Missing optional archives limit coverage. Use a fresh output folder for a reduced build.

```sql
SELECT * FROM persona_outfits WHERE persona='SURFER STING';
SELECT * FROM persona_moves WHERE short_name='THE WALL' AND slot=0;
SELECT * FROM parts WHERE preset_count=0 ORDER BY category,menu_index;
SELECT * FROM caw_texture_users WHERE caw_texture='pants04D.pup';
SELECT * FROM identity_leads WHERE clue='BENOIA';
```
