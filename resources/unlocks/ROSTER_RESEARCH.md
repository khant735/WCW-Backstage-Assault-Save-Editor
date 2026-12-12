# Searching for missing wrestlers in Backstage Assault

**Scope** — USA PlayStation SLUS-01274. The known roster, animation banks and all four outfit archives per row are accounted for. This pass found no additional playable character. Selection outside normal menus has not been tested. Reusing a move or rebuilding an outfit in Create a Superstar would demonstrate access to that asset alone.

## Start with the evidence

Open the downloaded [offline viewer](WCW_Unlock_Viewer.html). In **Mayhem comparison**, search for “No roster match”. In **Wrestler leads**, look for a name, ID, costume part or animation code. **Move usage** separates direct assignments from incoming move references and archive presence. **Clip matches** groups identical payloads. **Roster checks** shows which input archives the builder actually tested.

| Evidence | What the disc shows | Interpretation |
|---|---|---|
| [Mayhem comparison](mayhem_comparison.csv) | 56 published entries compared, 29 map to 28 Backstage Assault rows. Sting and Wolfpac Sting share row 58. | The remaining 27 entries are candidates for research. The Mayhem list is a secondary source and includes bonus characters. Its hidden flag applies only to Mayhem. |
| [Roster audit](roster_audit.csv) | DATA.BIG/wrestler.pch begins with KCHR, 64 records of 508 bytes from 0x0C. IDs at +0x1F6 cover 0–63 once each. The following three bytes give the code. | 58 named rows and six custom templates. Custom F uses ID 2 with bt.cat. Booker T uses ID 4 with bx.cat. An ID is distinct from a row index. |
| Animation inventory | The 64 two-letter CAT filenames match the 64 row codes. Each preset has 155 fields, with an extra move at +0x1EE included in that count. | No spare two-letter bank. A character could share an archive, so this alone cannot exclude another selector. |
| Appearance inventory | COSTUMES.BIG has exactly 256 matching member names. CAW_DATA.BIG/wrestler.bin after its first 140 bytes equals 256 × 246 preset bytes followed by the entire 7,144-byte cawbin.big/cawcolor.bin. | No extra preset after the known outfits. The 140-byte prefix is outside this comparison. |
| Front end | Both sets of numeric IDs in portrait.psh and FE_PINUP.BIG match the 58 named IDs. WIRE, LOCF, LOCM, wire.psh and femwire.psh have no numeric link. | Preserve as graphics. There is no separate character assignment established by these labels. |
| [Move inventory](move_inventory.csv) | 221 of 557 records have direct preset assignments. The other 336 include reactions, base actions, 16 taunts and a sentinel. | Absence from defaults does not establish a lock. Only 11 entries have identified move lock bits. |
| [Payload groups](payload_groups.csv) | 4,757 CAT records, one empty. The 4,756 nonempty records yield 574 SHA-256 groups. | Groups use the declared payload bytes after the eight-byte ID and size header. Identical bytes can have different move IDs or callers. |

## Motion and part leads

| Search term | Observations |
|---|---|
| Chris Benoit | 523 BENOIA is Death Sign. BB.cat and DH.cat ordinal 6 share all 1,404 bytes with g523.cat and taunt1.cat. Bam Bam Bigelow and Don Harris use it. No diving headbutt connection was established. |
| Chris Jericho | 532 JERICHIP occurs in g532.cat and taunt2.cat. 385 Liontamer occurs in g385.cat and usobs1.cat. Neither has a direct default assignment. Liontamer has a move lock at 0x290 mask 0x80. JERICHIP has no entry in that lock table. |
| Juventud Guerrera | JUVIDRVT 522 is assigned to Daffney, Evan Karagias and Shannon Moore. JUVIA 531 is assigned to Vampiro. The JUVI text hit occurs within an animation code. |
| Randy Savage | MACHB 530 is used by Bryan Clark, General Rection and Scott Steiner. MACHA 545 is used by Crowbar. The abbreviations are ambiguous. |
| Curt Hennig | SUPHENN 184 and SUPHENN_D 185 are the Fisherman Suplex and partner record. Six presets use 184. |
| Rick Steiner | DOGBARKT 528 is a thematic lead. It has a move lock at 0x290 mask 0x02. That bit concerns a taunt. |
| Chavo Guerrero Jr. | Lt. Loco is row 41, ID 57, lo.cat. CHAVO TRUNKS is pants selector 77 (0x4D). No preset selects it. Both pants04D.pup and pants14D.pup exist. Neither matches a stored costume layer byte for byte. No second Chavo outfit is established. |
| Arn Anderson and Steve McMichael | HORSEMEN appears in shirt logo 18/17 and back logo 19/18. Both have zero default selections. Shared faction graphics cannot identify an individual. |
| Dustin Rhodes / Seven | FLUFF.OVR 0x462E refers to a series of seven matches. This hit is a false positive. |
| Comparison controls | Chartbuster uses STNCLDSTNR. Other code names include ROCKBOTM, ROCKELBO, PEDIGREE and VALVENIS. A recognizable reference can survive in a move available to unrelated characters. |

**The three out-of-range records are duplicates.** g557.cat has the 1,328-byte payload of 555 Wolfpac Howl. g558.cat and g559.cat both carry the 3,368-byte payload of 556 Zombie Taunt. See [unlisted clips](unlisted_clips.csv) for digests. This does not establish why the additional IDs exist. A direct comparison to original Mayhem animation data remains outstanding.

## Evidence needed for a playable character

1. Trace an independent selection or remap in the front end, match setup or an overlay. Record the exact input value and resolved roster row. Check for fallback to an existing row, custom slot or placeholder.
2. Compare the appearance source, loaded CAT bank, assigned move fields, name, portrait and any shared flags against that row. Preserve the archive path and ordinal. A different costume can reuse a whole moveset.
3. Verify a reproducible match start with player control, correct appearance and working moves. Repeat from a clean launch. Log the build, save state and selection path. Report a selectable persona separately from a new roster entry.

No untested character-select codes or invented save masks are included.

## Reproduce the joins

Run the [builder and viewer instructions](README.md) with all optional inputs including CAW_DATA.BIG. Then run `python tools/test_unlock_history.py output/WCW_Unlocks.sqlite`.

```sql
SELECT * FROM mayhem_comparison WHERE roster_index IS NULL;
SELECT * FROM historical_outfits WHERE search_name='Wrath';
SELECT * FROM lead_parts WHERE search_name='Chavo Guerrero Jr.';
SELECT * FROM lead_clips WHERE clue='BENOIA';
SELECT * FROM move_inventory WHERE default_users='' AND name LIKE 'TAUNT%';
SELECT * FROM payload_groups WHERE locations LIKE '%g559.cat%';
```

## Historical sources and editorial choices

The two editable inputs are [Mayhem names](mayhem_reference.csv) and [historical search terms](history_reference.csv). The latter includes proposed search aliases from project research. Source labels below identify the basis for the comparison or timeline. They do not authenticate every alias as an in-game persona. First ASCII hits cover the person and aliases of three or more characters in the listed files, case-insensitively. Blank hits do not exclude alternate spellings, compressed data or other files. Costume slots use zero-based numbering.

- **Mayhem** — [The SmackDown Hotel numbered list](https://www.thesmackdownhotel.com/games/wcw-mayhem), including the hidden annotations. Punctuation is normalized. The order is a reference list and cannot be used as a PS1 character ID.
- **MIA** — [Misfits in Action membership](https://en.wikipedia.org/wiki/Misfits_in_Action) and [Chavo Guerrero career results](https://www.onlineworldofwrestling.com/profile/chavo-guerrero/). These explain Lt. Loco, Cpl. Cajun, General Rection, AWOL and G.I. Bro.
- **Clark**, **Sarge** and **Harris** — [Wrath / Bryan Clark](https://www.thesmackdownhotel.com/wrestlers/adam-bomb-bryan-clark-wrath), [DeWayne Bruce](https://www.mobygames.com/person/460221/dewayne-bruce/) and [Creative Control](https://www.onlineworldofwrestling.com/profiles_old/h/harris-brothers.html). Gerald and Patrick are retained as team clues.
- **Jericho** and **Raven** — [Jericho WWF debut](https://www.wwe.com/classics/25-moments-that-defined-the-attitude-era) and [Raven career and video dates](https://www.wwe.com/superstars/raven?page=1). Both appeared elsewhere before Mayhem shipped.
- **Radicalz** — [31 January 2000 Raw](https://www.cagesideseats.com/2014/1/31/5101368/on-this-date-in-wwf-history-the-radicalz-debut-on-monday-night-raw). Benoit, Eddie Guerrero, Dean Malenko and Perry Saturn appeared together before the end of WCW.
- **Regal**, **Molly**, **Hall** and **Juvi** — [Regal career](https://en.wikipedia.org/wiki/William_Regal), [Molly Holly career dates](https://www.thesmackdownhotel.com/wrestlers/molly-holly), [Hall contract summary](https://indeedwrestling.blogspot.com/2023/03/wcw-payroll-contract-info-1996-2000.html) and [Guerrera career](https://en.wikipedia.org/wiki/Juventud_Guerrera). Mona and Scott Hall remain on disc despite their departures. Departure dates alone cannot determine roster membership.
- **Disc** means the Backstage Assault identity was read from the USA files. **Research** marks project suggestions and comparison controls. Historical alternate names are search aids. Individual move associations and file candidates remain provisional.
