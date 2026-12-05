# CAW_PSX.BIG audit — 2026-12-05

Scope: supplied USA SLUS-01274 archive, read-only format research. No original assets or reconstructed archive committed.

## Archive round trip

- Physical size: 2470385 bytes; declared logical size: 2464607 bytes.
- Original and independently reconstructed SHA-256: `cee52f3f72df8d7f6d20d2d10abfb88a728864449038e0a6c9b505d5e24bb297`.
- BIGF has 1622 unique filenames, all PUP, no subarchives, and every entry starts with RefPack 10 FB. Directory end 34078 = 16 + 1622*21 (eight bytes of big-endian offset and stored length, 12 filename bytes and one NUL).
- All entry offsets are 8-byte aligned. The 5778 bytes of inter-entry and initial padding are exclusively zero. No trailing pad, overlap or unaccounted bytes. Declared size is directory end plus sum of stored lengths (2430529), NOT the physical file extent. Do not truncate at the declared logical size.
- Each of 1622 PUP payloads was decoded, parsed into fields, serialized, independently encoded with the existing RefPack encoder, and compared with original compressed bytes; 1622 exact, zero failures. Padding was generated from 8-byte alignment, not copied. All bytes match, including header and directory. Total decoded payload size 11305184 bytes.

## PUP structure

| Offset | Field |
| --- | --- |
| 0x000–0x00F | Four LE u32 values; first 0–3, remaining three zero |
| 0x010–0x30F | Three 256-byte mask tables, values 00 or FF |
| 0x310–0x31F | SHPP, LE total SHPP size, image count=1, GIMX |
| 0x320–0x327 | Four-byte internal image name and LE offset 0x20 |
| 0x328–0x32F | Eight-byte metadata marker |
| 0x330–0x33F | LE image header: u32 = ((width*height+16)<<8) + 0x41; u16 width, height and four additional zero u16 fields |
| 0x340 onward | width*height one-byte indices |
| 0x340+width*height | 16-byte palette header, same in every entry |
| immediately thereafter | 256 LE u16 palette entries (512 bytes) |

Every payload ends exactly after its palette. PUP sizes: 5456 (846 entries), 7504 (353), 9552 (423). Dimensions: 32x128=279; 64x64=567; 64x96=353; 64x128=423. Declared mask mode distribution: 0=115, 1=1218, 2=230, 3=59. Three exceptions to mode equaling nonzero-mask count: pants10A.pup (1/0), glove106.pup (2/1), boots01A.pup (1/0). Two exceptions to the candidate internal image-name pattern (first filename letter + three-character suffix): headb001.pup (hdb2), heads001.pup (hds2). Preserve these original values; do not normalize them. 36 filename prefix families. Native meaning of all masks/texture application not certified by this structural check.

## Native directory path (static)

Earlier conversation reports the CAW_PSX.BIG filename at raw FLUFF.OVR offset 0x872C. With previously established FLUFF load base 0x800B1B20, this corresponds to 0x800BA24C. No raw overlay supplied in this turn, so filename association relies on historical research; generated instruction evidence is current.

- In RECOMP generated/overlays_static_0001.c lines 584855–586700, 800E93BC loads 0x800BA24C at 800E93C0–C4 and calls 800E9274 at 800E93CC.
- 800E9274 calls 80072320 with a1=16, reads a word at returned pointer+8, explicitly byte-swaps it at 800E92C4–E4, allocates (count<<4)|4 via 8006FFF8, stores count at table+0, then starts at file buffer+16. Loop 800E930C–937C reads two four-byte big-endian values, copies eight filename bytes via 80058840, advances input filename by 13 and output row by 16. This exactly matches the supplied archive's fixed 21-byte directory records. Table storage: count followed by 16-byte rows (first eight filename bytes, offset and size), total allocation 25956 bytes.
- 800E93BC stores the returned directory table at 801124A8, scans row sizes at table+16 with stride 16, rounds maximum up to 16-byte boundary and allocates a scratch buffer stored at 801124C8. Observed maximum stored entry is 7685 bytes (pants17F.pup), predicted aligned allocation 7696.
- 800E91E8 compares the first two filename words and returns the two stored values via output pointers (800E9200–925C). 800E9DC0 calls it using table pointer 801124A8 and outputs 80112284 and 80112278; on success the code opens the same filename address at 800E9DD0–DC with call 800649D8 and stores return at 80112270. Native selection and streaming state machine require further trace beyond this directory path. No live MIPS execution performed.
- 80072320 wrapper appears in generated/SLUS_012.74_full_34.c line 7421; it passes saved arguments to a callback path via 80072620 and 800652D0.

## Reproduction

Run `python tools/caw_psx_archive_audit.py /path/to/CAW_PSX.BIG` with normal assertions enabled (no -O). The script reports a nonzero exit code if any compressed encoding differs even if original stored bytes are retained for diagnostic comparison. Tested with existing shared RefPack decoder/encoder, identical to the versions in both repos. All assertions passed, 1622 exact encodes. This audit certifies archive round trip and structural fields, not complete renderer semantics or Windows GUI behavior.

Next disc archive: COSTUMES.BIG. Native palette/mask application and streaming/decompression handoff remain targeted research tasks. No change to either project's runtime or Save Editor behavior.
