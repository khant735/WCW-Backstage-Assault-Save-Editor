# DATA.BIG structural round-trip audit (PS1)

Run locally against the original archive:

```sh
python tools/data_archive_audit.py /path/to/DATA.BIG
```

Read-only audit; no original binaries, sprites, text strings, motions or other asset payloads are included here. The verifier reconstructs a temporary in-memory representation and checks each member and the outer archive for equality. It does **not** claim to decode the packed animation codec or the unknown KCHR fields.

## Verified results

- Physical length: 10,594,505 bytes. Header logical size: 10,594,501 bytes. Directory ends at 6,746. Four-byte alignment; four zero padding bytes total.
- Original and reconstructed SHA-256: `2b56d4d541e7c72e6847b0aecd3ea7e8b4f5fd105f685414f7b90958fb2a15a4`.
- 399 members: 395 CAT, plus wcwicons.psh, wrestler.pch, motdefs.bin and credits.psx. No top-level RefPack wrapper.
- All members individually reconstructed byte-exactly with typed containers and opaque payload preservation as specified below.

## CAT motion catalogues

Little-endian u32 count, then count u32 offsets relative to end of directory. Each record is u32 motion ID, u32 payload length and that many bytes. All 4,757 records (10,436,324 payload bytes) are accounted for; 558 distinct IDs in 0–559, excluding 424 and 425. No duplicate ID within a catalogue. BASE.cat ID 0 is empty.

For 4,753 common nonempty records:

| First four bytes | Records |
| --- | ---: |
| 04 05 50 01 | 3,242 |
| 04 06 50 01 | 1,476 |
| 04 06 50 02 | 34 |
| 04 05 50 02 | 1 |

16-byte header (<4B6H); +8 u16 stream end (payload-relative), +10 u16 descriptor count, +12 u16 candidate event count, +14 u16 candidate frame count. The interpretations of the last two fields require native confirmation. The following count*8 descriptors each have layout <HBBI: first u16 is a payload-relative packed-stream offset, with zero sentinel. Nonzero offsets are ordered and bounded by the end of the table and stream end. Descriptor counts 57/59/63/69 occur 233/5/4088/427 times. Remaining descriptor fields are not decoded. The stream-end boundary is followed by the candidate event count times eight bytes (24,989 rows total), rebuilt as four u16 fields without assigning semantics. Mode 1 then ends or has CD CD padding; the 35 mode-2 records have extra opaque suffix bytes (3,944 total).

The remaining three nonempty records (BASE.cat IDs 4, 50, 66) use signature 04 00 50 FF. Header is 10 bytes (<4B3H), +4 count=59 and +6 stream end; descriptor table is 59*10 bytes (<5H), with the last u16 a payload-relative offset and FFFF sentinel. Stream starts at 600. Stream end is 1158/1174/1226 respectively, followed by CD CD.

All packed spans are retained separately at descriptor boundaries, amounting to 7,744,350 bytes, including any gaps. This establishes framing and boundaries, not interpretation/re-encoding of motion samples. Native decoder, channels, bit packing, event meanings and mode-2 suffix semantics remain open.

## MDEF

Magic MDEF, u32 count (322), absolute u32 offset array, then records with 8-byte NUL-padded CAT stem, u16 additional-ID count, u16 first ID, additional u16 IDs, CD padding to four bytes. All 322 named CATs match by case-insensitive stem and exactly equal their corresponding ID sets; 249 order matches and 73 differ. Order preserved, not presumed interchangeable. 73 CATs are not named in MDEF.

## KCHR

wrestler.pch is 72,294 bytes. Header KCHR, u32 count=64, u32 stride=508. First four u32 values per wrestler are offsets into a 5,952-byte mixed string/data table beginning at 32,528 (length field at 32,524). All 256 references are distinct, ordered and point to NUL-terminated strings. Bytes between string terminators and subsequent references are preserved, including mixed data after fourth strings.

At 38,480, u32 secondary count=557; 28-byte rows start at 38,484. First two u32 references per row point into the 18,210-byte final string/mixed table (length at 54,080, data at 54,084). 1,114 distinct ordered references; final trailing mixed bytes retained. Other row fields are opaque in this audit.

Native static corroboration from generated main executable shard 02: 8001B1C0 stores the database pointer at 80097820; 8001B1F4 reads count at +4; 8001B59C computes base+12+index*508; 8001B21C computes the first table base and resolves the initial four relative references in the copied row. This is static evidence, not an execution trace.

Existing Save Editor resource cross-check: concatenating each wrestler row's [0x2A:0x15E] and [0x1EE:0x1F0] reproduces the existing 19,840-byte resources/moveset_presets.bin exactly, SHA-256 f6b71e39272ad5fc8a34a9e83756c6b217fe33c84dcbff0ce483b167ebc16de6. This confirms earlier preset extraction research with the uploaded source.

## Other members

- credits.psx: 376 NUL-terminated byte strings, u32 count and absolute u32 offsets. All offsets regenerated.
- wcwicons.psh: 624-byte SHPP, 3 directory entries, offsets 48, 240, 432. Each 192-byte block contains a 16-byte header (type 0x40, image size 144, 16x16), 128 packed pixel bytes, 16-byte palette header and 16 u16 palette values. Pixel nibbles independently unpacked and repacked, all other bits preserved. No rendered assets written.

## Tracker interpretation

EXACT_STRUCTURAL_MOTION_CODEC_PENDING means the entire original file was rebuilt exactly but unresolved packed motion streams and KCHR fields remain opaque. It must not be counted as full animation decode/re-encode or runtime compatibility. Next archive in disc order: FE_MAIN.BIG.
