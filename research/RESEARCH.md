# WCW save research v2
Verified raw save and card1 extraction are byte-identical. Absolute file offsets:
- 0000–01FF: protected PS1 header, palette and three icons.
- 0200–0203: EE 42 64 01; meaning unknown.
- 02A4–03BB: ten 28-byte candidate records, each starting with a name (BOOKER T., GOODE, RIC FLAIR, DA-BONE, BIG VITO, DA5ID, MURO, BIG MAC, RANDO!, DANA). Record purpose unknown.
- 2200–3FFF: 7680 bytes of FF in this sample; not proven unused.
- Payload CRC32 62D6FCCF and byte sum 001E1C44 are diagnostic only.
No confirmed gameplay field or internal checksum algorithm yet. Do not assume zero or FF bytes are unused.

Run Launch_WCWSaveEditor.bat with Python 3 and Tk installed. Open original save, change one in-game option, save separately, compare via CSV. Repeat with each option and with an unchanged resave as a control. Export edited files to a new filename; original files are not overwritten. GUI timer uses provisional 250 ms interval. Python syntax and input extraction tested; Windows GUI and game acceptance not tested.

## Stage 6 — checksum
Source: generated/SLUS_012.74_full_33.c, function 800708A0 (seed bytes EA FB, table at 80090EC0); generated/overlays_static_0001.c, functions 800D4E20 and 800D4E58 (lengths 126 and 7422 after skipping two bytes), stores at 800E5330 and 800E5338. Reflected CRC-16 polynomial A001, seed FBEA, no final XOR reproduces both original stored values: 42EE and BA94. First coverage 0202–027F; second 0502–21FF. Other serialization paths remain to be audited. Editor exports corrected checksums and protects checksum bytes and FF-filled tail from manual edits. Original save unchanged; game acceptance and GUI not tested.

## Stage 9 — setting pairs
Source: generated/overlays_static_0001.c. Functions 800C92FC, 800C923C, 800C9284, 800C92CC read offsets +8,+9,+10,+11 and store scaled values at +4,+5,+6,+7 relative to 80093448. Formula floor(value*127/16). Labels and actual menu bounds not established; editor uses provisional 0–16 based on scaling. Only changed settings are synchronised. Raw editing remains experimental.

## Stage 10 — binary options
Overlay 0001: 800C869C–800C86B0 replaces bit 0 of the word at 80093454; 800C86E8–800C86FC replaces bit 1. 800C82E4–800C82F4 reads bit 0 into 80110A0D; 800C8330–800C8344 reads bit 1 into 80110A0B. 800C89E8–800C8A3C copies both back. Actual menu labels unknown. Editor preserves other bits; tests passed on original save, GUI/game not tested.

## Stage 11 — record identifiers
Overlay 0001: instructions 800C25D4 (80620030), 800C25E4 (80620033), 800C2618 (80620030) are signed LB loads. 800C2610 loads -1; 800C2628 bounds iteration to eight and 800C2630 advances 0x398. Initializer 800D4F50 and 800D4F54 stores -1 to both fields. Read-only record inspector added; record purpose remains unknown.

## v7
Experimental wrestler unlock editor. FLUFF.OVR base 0x800B1B20: 0x800DF38C lookup and 0x800C6ACC call, 0x800C6AD8 branch on set. Clear bit is candidate available. Costume routine 0x800DEE14 checks mask then pair table at 0x8010EB04; no costume editing added. Arena polarity unresolved. All 64 database IDs included, including templates; not proof all are playable. Automated byte isolation, roundtrip and CRC tests passed; GUI and gameplay untested.

## v8 costume groups
Original FLUFF.OVR table at 0x5CFE4 matches 19 CSV pairs and FF FF terminator. Twelve wrestler-level switches at 0x288–0x28F; clear = candidate available. Unknown bits preserved by costume controls. Automated individual and bulk round-trip, checksum, size and memory-card import tests passed. GUI and gameplay not tested. Arena and other flags remain unclassified.

## v9 arena restrictions
Original FLUFF.OVR 800DF3C0–800DF3E0 clears primary arena byte 0292 alongside other restrictions, without touching 042B. Editor clears selected low seven bits only, preserving bit 7, progression and all other bytes. Arena names from file 7718 pointer table. Original save tests: all seven individual masks and unlock-all, both CRCs unchanged. Exhibition consumer and in-game behavior not verified. Note actual reward routine loads pointer address 800C9238, not 800B9238; runtime mapping unresolved.

## v10 experimental CAW bonuses
Dedicated byte edits at 0x0439 + ID, IDs 0–62 only. ID 63 is displayed read-only in this dialog; existing generic hex editing remains available. Caps are inferred from the original database's first seven attributes and the 70-point calculation at 800DFDBC–800DFE40. They may differ for modified runtime rosters. No CAW record or progression bytes are changed by this dialog. Automated tests on the original save verified 63 individual edits, unchanged CRCs and rejection of ID 63. GUI and gameplay untested.

## v11 direct CAW editor
Original save: all eight records have FF at +30 and +33. FLUFF instructions 800C97E0–800C9818 independently checked: ninth value masked and stored at +170, identifiers written at +30/+32/+33. Dedicated editor changes only +31 and +16C–16F; ninth and names remain read-only/unmapped. Conservative standard limit 10 per value and 70 combined including unallocated points is an editor policy, not verified game enforcement. Experimental mode permits 15 per value and combined values above 70. Empty/uncertain slots rejected. Synthetic populated records tested for all eight slots, preservation and CRC repair; no real populated save or GUI/game test. Existing generic hex editor remains unrestricted within its existing allowed ranges.

## v12
Name buffers +0x00 and +0x16; 21 printable ASCII characters maximum, conservative policy. Separate name-only apply, optional sync, preserves bytes after terminator. Synthetic slot tests only; semantic labels and GUI/game tests pending.

## Stage 83 / v13
Read-only appearance inspector. Mapping CSV offsets independently matched all 40 bytes of FLUFF.OVR at file 0x5E328. Menu names and choices are candidates, not confirmed asset IDs. Empty records protected. Synthetic tests only; no GUI/game validation.

Stage 87: FLUFF 800C999C calls 800C25BC, which searches 8009374C in 0x398 strides; return stored at 80110DAC, copied to at 800C9A20. Experimental numeric selector editing only; group 0 protected; parameters unchanged. Preset import deferred.

## Stage 88 / v15
Experimental preset importer: 64 configurations, four variants each. Uses original mapping and special-value substitutions; preserves unrelated fields and unused parameter positions. Trailing fields follow flagged group order. CRC repair on export. No live game validation.

Stage 89: candidate group-major, selection-major, parameter-major defaults copied verbatim from original cawcolor.bin (7144 bytes). No preset sentinel normalization applied to defaults: native default consumer not fully resolved. Group 0 and inverted groups 21/31 protected in default mode. Existing selector-only mode retained.

## Stage 90 / v17
Read-only named combobox with explicit numeric IDs, numeric fallback for missing labels, preserve parameters by default. Menu-to-ID association remains provisional.
Named options: 1014
Numeric fallback options: 0
Selector isolation tests passed: 8112
Python import passed.
GUI and game not tested.

## Stage 108
Original FLUFF.OVR SHA256 cd6406052aab017f1d5ee3b3b980809d8c2a56f71f5e39b095cd22a4c2d434fd
At 800ECEAC, 800ECEE4, 800ECEF4 the code loads parameter bytes 0,1,2; 800ECEB4 and 800ECF14 load byte 3. 800ECF44 calls the intensity adjustment helper. 800ECF4C–800ECF80 packs the output as RGB555. The first three bytes are candidate tint components, not direct final palette colours. The raw swatch is illustrative only. Unmapped parameters are protected. GUI and game execution not tested.

Stage 116: original KCHR +2A..15D copied to CAW +36..169 per Stage115 mapping. Experimental full-region transfer, no individual field edits. CRC repaired on save.
512 original imports with exact boundary and CRC checks passed; 56 CAW transfers; 8 empty rejects; 8 backup round trips. GUI/game untested.

Stage 131: extended transfer to 310 bytes. Original +1EE maps to CAW +16A; all 64 standard presets independently matched DATA.BIG. FLUFF 800D1C74/80 loads saved value into 80110E48; 800D2DC0/C8 updates from table; 800D3A2C persists. Exact menu label unresolved. Legacy 308-byte imports preserve additional motion. SHA256 DATA.BIG 2b56d4d541e7c72e6847b0aecd3ea7e8b4f5fd105f685414f7b90958fb2a15a4

## Native game settings audit — 4 December 2026

Scope: original PS1 menus observed in RECOMP, not PC-only Advanced Options. Fourteen labels to resolve. Stage 9/10 candidates are not semantic identifications. Rechecked generated overlay 0001 in RECOMP, including bit updates at 800C869C and 800C86E8; these preserve other bits but do not identify the labels.

| Menu | Field | Current evidence |
| --- | --- | --- |
| Global Options | Music Volume | One of four candidate slider pairs; order unverified |
| Global Options | Speech Volume | Same |
| Global Options | Sound FX | Same |
| Global Options | Crowd Volume | Same |
| Global Options | Realism | Unmapped; possible binary candidate |
| Global Options | Vibration | Unmapped; possible binary candidate |
| Settings | Players | Unmapped; persistence unknown |
| Settings | Difficulty | Unmapped; persistence unknown |
| Settings | Special Rules | Unmapped; persistence unknown |
| Settings | Brawl Length | Unmapped; persistence unknown |
| Settings | Submission | Unmapped; persistence unknown |
| Settings | Knock Outs | Unmapped; persistence unknown |
| Pause Options | Move Names | Unmapped; persistence unknown |
| Pause Options | Intro Videos | Unmapped; persistence unknown |

### Controlled save comparison protocol
1. Back up the memory card. Export a baseline 16384-byte RAW single save and an unchanged resave control.
2. Starting from the same baseline for every test, change exactly one menu item, explicitly save through the game, then export the raw save. Name each file after the option and value. For sliders use minimum and maximum; for toggles use opposite state; for enumerations capture every available value separately.
3. Compare absolute offsets against baseline and unchanged control. Separate CRC bytes 0200–0201 and 0500–0501 from payload changes. Inspect candidate bytes 0204–020B and bits at 020C, but compare the entire file, not only the general CRC region.
4. Reload each changed save and verify the menu value survives a restart. If no reproducible save delta exists, investigate runtime state and serialization before claiming the setting is editable.
5. For each confirmed mapping record offset, mask, encoding, allowed values, default if established, and reload evidence. Preserve unrelated bits and existing checksum coverage. Do not expose named write controls until mapping is supported.

Existing experimental Settings and Options controls remain unchanged. No new save writes or runtime hooks are authorized by this audit alone.
