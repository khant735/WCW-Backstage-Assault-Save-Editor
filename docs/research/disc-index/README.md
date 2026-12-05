# USA disc contents — non-audio / non-FMV index

Metadata-only directory inventory of the original SLUS-01274 MODE2/2352 BIN (702,514,176 bytes), verified 2026-12-05. No original payloads are included.

## Scope

20 ISO9660 root files, 7,378 nested BIGF member occurrences (including 261 nested BIGF containers), and 8,075 separately indexed internal structural records. Root-file and nested member SHA-256 values all matched the earlier disc and recursive inventory checkpoints; only root hashes are published here. All nested member occurrences, including repeated names and identical contents, are retained.

Excluded: ZSOUND.BIG, ZZMUSIC.BIG, ZZSPEECH.BIG, FMV/ and FMV1/ (52 XA entries), and ZZZZZZZZ.PAD (dummy padding). No media exports.

## Index

[Root directory (CSV)](disc_root.csv) contains exact byte sizes, LBAs, SHA-256, magic and existing audit status. The child CSVs below contain stored directory records; .records CSVs list bounded internal records in recognized non-BIGF containers. Large CSVs are split in original traversal order, each with its own header.

| Root file | BIGF members | Internal records | Member CSVs | Record CSVs |
|---|---:|---:|---|---|
| CAW_DATA.BIG | 101 | 0 | [1](CAW_DATA.BIG.csv) | — |
| CAW_PSX.BIG | 1622 | 0 | [1](CAW_PSX.BIG.part01.csv), [2](CAW_PSX.BIG.part02.csv), [3](CAW_PSX.BIG.part03.csv) | — |
| COSTUMES.BIG | 4497 | 0 | [1](COSTUMES.BIG.part01.csv), [2](COSTUMES.BIG.part02.csv), [3](COSTUMES.BIG.part03.csv), [4](COSTUMES.BIG.part04.csv), [5](COSTUMES.BIG.part05.csv), [6](COSTUMES.BIG.part06.csv), [7](COSTUMES.BIG.part07.csv), [8](COSTUMES.BIG.part08.csv) | — |
| DATA.BIG | 399 | 5082 | [1](DATA.BIG.csv) | [1](DATA.BIG.records.part01.csv), [2](DATA.BIG.records.part02.csv), [3](DATA.BIG.records.part03.csv), [4](DATA.BIG.records.part04.csv), [5](DATA.BIG.records.part05.csv), [6](DATA.BIG.records.part06.csv), [7](DATA.BIG.records.part07.csv) |
| FE_MAIN.BIG | 101 | 194 | [1](FE_MAIN.BIG.csv) | [1](FE_MAIN.BIG.records.csv) |
| FE_ONCE.BIG | 48 | 66 | [1](FE_ONCE.BIG.csv) | [1](FE_ONCE.BIG.records.csv) |
| FE_PINUP.BIG | 60 | 60 | [1](FE_PINUP.BIG.csv) | [1](FE_PINUP.BIG.records.csv) |
| FE_SEC.BIG | 0 | 0 | — | — |
| FILESYS.BIG | 0 | 0 | — | — |
| FLUFF.OVR | 0 | 0 | — | — |
| FONTS.BIG | 4 | 213 | [1](FONTS.BIG.csv) | [1](FONTS.BIG.records.csv) |
| GAME.OVR | 0 | 0 | — | — |
| HUD.BIG | 14 | 33 | [1](HUD.BIG.csv) | [1](HUD.BIG.records.csv) |
| LICENSEA.DAT | 0 | 0 | — | — |
| LOADSCRN.BIG | 26 | 26 | [1](LOADSCRN.BIG.csv) | [1](LOADSCRN.BIG.records.csv) |
| MOD3D.BIG | 485 | 2380 | [1](MOD3D.BIG.csv) | [1](MOD3D.BIG.records.part01.csv), [2](MOD3D.BIG.records.part02.csv), [3](MOD3D.BIG.records.part03.csv), [4](MOD3D.BIG.records.part04.csv) |
| N64VS.BIG | 3 | 3 | [1](N64VS.BIG.csv) | [1](N64VS.BIG.records.csv) |
| POPUP.BIG | 18 | 18 | [1](POPUP.BIG.csv) | [1](POPUP.BIG.records.csv) |
| SLUS_012.74 | 0 | 0 | — | — |
| SYSTEM.CNF | 0 | 0 | — | — |

## Reading the index

- BIGF ordinal_path is the slash-delimited chain of zero-based directory ordinals from the root archive. It is the unique occurrence key together with root, even when names repeat. The path column retains directory names; offset_relative_to_parent is relative to the immediate container, not an ISO LBA. Magic is the first four stored bytes in hex.
- Internal record offsets are relative to the parent member. They include the bounded record envelope rather than a decoded payload. Record kind plus ordinal plus parent occurrence uniquely identifies an internal record. Numeric names/IDs are identifiers, not inferred filenames.
- Internal entries: 4,757 CAT motion records, 2,420 directly stored SHPP image blocks, 363 BSE records, 322 MDEF reference records, 209 FNTP glyph records, and 4 FNTP atlas blocks. These are not additional filesystem files.
- RefPack-compressed PUP and BIN members remain listed individually as stored files; internal decoded planes, masks, palette elements and other fields are not independent directory files and are not listed as such. Raw overlays, executable, boot config, FE_SEC filler, empty FILESYS and unrecognized or opaque leaf structures are not expanded into invented files. No claim of complete semantic decoding.

## Verification

The 20 root hashes match DISC_ROUND_TRIP_PROGRESS.csv. Each of 7,378 BIGF member records matched the recovered WCW15B55_Recursive_Inventory.zip by path, depth, ordinal, parent-relative offset, size, magic and SHA-256. Every archive directory and member extent was bounds-checked, and recognized internal record tables were independently read from the restored original disc. The original game data remains local.

CSV integrity hashes are listed in [SHA256SUMS.txt](SHA256SUMS.txt). Existing audit status and format descriptions remain in the parent research and docs directories.
