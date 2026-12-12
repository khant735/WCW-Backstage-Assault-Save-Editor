# WCW Backstage Assault · USA unlock database

Download [WCW_Unlock_Viewer.html](WCW_Unlock_Viewer.html) using the GitHub download button and open the file locally in a modern browser with gzip DecompressionStream support. The viewer includes a compressed snapshot of the tables. It can inspect an extracted USA .sav offline, checking only its size and SC header. It never modifies the save. The database builder below regenerates SQLite and CSV files only.
Run `python tools/unlock_database.py /path/to/extracted/files output` from the repository root with Python 3.10+. Supply original DATA.BIG, FLUFF.OVR and GAME.OVR from SLUS-01274. The tool verifies file hashes, reads the repository's menu and preset tables, then creates WCW_Unlocks.sqlite and corresponding CSV files. No save or disc files are changed.

Offsets are hexadecimal byte positions in an extracted 16 KiB save. A set bit means locked for the named move, permanent arena and costume flags. Blank fields mean no mapping established here. The evidence is static disc analysis. Individual rewards have not all been reproduced in gameplay.

## Moves

FLUFF 0x800E18E0 maps move IDs to 16 entries at 0x8010EB30. The last five are zero and ID zero is excluded. 0x800E193C reads RAM 0x800934D8, 0x800E1B88 counts the first 11 and 0x800E1A68 scans for the first set bit, displays a notification and clears it. The call at 0x800DB948 is conditional. Preserve bits 3–7 at 0x291. The exact gameplay prerequisites remain under investigation.

DATA.BIG wrestler.pch contains 557 records at 0x9654, stride 28, with two string offsets into 0xD344. These include paired animations, base movement and a sentinel. Only 11 are in move_locks. FLUFF 0x800BD0D8 builds the display table and 0x800BD468 retrieves a name. Original record names may include category prefixes.

## Arenas and doors

FLUFF 0x800DF214 selects 0x292 or 0x42B under mode mask 0x00080000. The progress field 0x3BA is separate, with set bits recording progress at 0x800DF4E4. Reward masks come from three rows at 0x800B91C4. At 0x800DF730 the current bit is cleared in the permanent field only if included in that row. The alternate field is updated separately. Arena hints describe wins, without proving every mode grants the same result.

FLUFF 0x800BBEB0 builds the runtime mask. GAME 0x800CB130 reads IDs at 0x800E9F80 and signed destinations at 0x800EA118. 0x800CB294 uses the parallel link table at 0x800E9FC0. 0x800D5770–0x800D57B4 swaps destinations 4 and 5 and tests RAM 0x80095E3C. Sixteen nonzero object IDs have arena destinations. Fourteen have destination -1. The zero ID is unclassified. A clear bit allows further checks. Independent persistent door flags and physical door locations remain unverified.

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
