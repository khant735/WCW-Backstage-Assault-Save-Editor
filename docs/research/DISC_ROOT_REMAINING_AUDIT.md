# Original BIN/CUE root-file audit — files 20–24

Recovered the user's six previously saved split ZIP parts and opened the original
702,514,176-byte BIN with its MODE2/2352 CUE (298,688 sectors). The ISO9660
primary volume descriptor and root directory provide 24 regular root files.
The read-only verifier checks Mode 2 Form 1 sector framing, duplicate
subheaders, dual-endian directory extents, and SHA-256 for every root file.

```sh
python tools/disc_metadata_audit.py "/path/to/WCW Backstage Assault (USA).bin"
```

All 19 previously recorded source hashes match the restored BIN, including
SLUS_012.74. The results below are structural, not audio decoding.

## File 20 — SYSTEM.CNF

60 ASCII bytes, LBA 154274. Four ordered fields describe the boot target,
TCB count 4, event count 10, and initial stack 0x801FFFF0. The target exists
as the SLUS_012.74 ISO entry, and the stack matches the executable and RECOMP
configuration. Parsed fields reserialized in their original order with CRLF
line endings and terminal CRLF reproduce all 60 bytes; remaining 1,988 bytes
in the Form 1 payload are zero. SHA-256 (original and reconstructed):
`18d2d9c0f51e6102d05a514cccaaa47a58e428569b00c45011787a298c045cf5`.

Status: EXACT_BOOT_CONFIG.

## Files 21–23 — sound archives

| Archive | Physical bytes | Header-declared bytes | Directory end | Members | Anonymous |
|---|---:|---:|---:|---:|---:|
| ZSOUND.BIG | 21471472 | 21471405 | 10564 | 1172 | 1172 |
| ZZMUSIC.BIG | 45107052 | 45107052 | 340 | 36 | 36 |
| ZZSPEECH.BIG | 198867908 | 198867168 | 11716 | 1299 | 1298 |

All three are BIGF. Each anonymous record occupies nine bytes: two
big-endian 32-bit values (offset and length) and a zero terminator for its
empty filename. Speech has one additional named record, event.dat, at ordinal
1298 (zero-based). All 2,507 records fit within the physical files, in
non-overlapping ranges. The final sound-effect record ends 67 bytes beyond
the declared size and the final speech record ends 740 bytes beyond it;
both end exactly at their respective physical EOF. The surplus is therefore
inside a member, not removable archive padding.

ZSOUND: 32 zero alignment gaps (11 one-byte, seven two-byte, 14 three-byte);
first-four-byte marker counts include 1126 BNKl, 41 SSF followed by zero,
one MIDx and one CRDl. ZZMUSIC: all entries contiguous, including 34 SCHl
and two MIDx. ZZSPEECH: 185 four-byte zero gaps; 389 SCHl and 257 BNKl
starts; remaining starts are heterogeneous and not assigned codecs.

The current Save Editor BIG occurrence parser preserves all 1172/36/1299
members; tested against its matching previously audited source snapshot.
Its name-keyed mode rejects repeated empty names, as intended. Do not
replace anonymous records with a dictionary keyed by name; preserve
their ordinal and physical extent. No application behavior changed.

| Archive | Original SHA-256 |
|---|---|
| ZSOUND.BIG | b049ba16c0a8273b6fce662ebb74bf9a183dfeb54f66900a7012830a8b0a412f |
| ZZMUSIC.BIG | cc2b8051d8e939cf487f03fbd84372ea1f5a811dcc900c62ec911331bafa1916 |
| ZZSPEECH.BIG | e9b0713a5d1ec19ebe93353d88c63ed6c72bbcba26c52b92dee6d53856de8ff8 |

Status: RAW_AUDIO_DIRECTORY_VERIFIED for all three. Marker counts do not
establish complete audio codecs, semantic event mapping or native playback;
the reconstructed hashes remain blank.

## File 24 — ZZZZZZZZ.PAD

LBA 283889; exactly 30,000,000 bytes. All 256 byte values occur, including
117,043 zero bytes; histogram counts range from 116,910 to 117,451.
Empirical byte entropy is 7.99999948 bits/byte. This supports a high-entropy
padding hypothesis but establishes neither a specific generator nor
deterministic reproducibility. Do not substitute zeros on that evidence.

Original SHA-256:
`9d8f320df2fa667fc707df5ac7115aad82bda5ceccc1e1308e6520d440ad5d64`.

Status: EXCLUDED_DISC_PADDING. Source identity retained for provenance; no further generator/reconstruction research requested.

## Scope correction and tests

The 24-file progress tracker covers root files only. FMV contains 31 XA
directory entries and FMV1 contains 21 (52 combined). The user confirms the earlier conversion to MP4 was completed and delivered as
`WCW_FMV_H264_MP3_320_Part1.zip` and `WCW_FMV_H264_MP3_320_Part2.zip`.
Status: CONVERSION_COMPLETED_USER_CONFIRMED (H.264 video, MP3 320 kbps,
44.1 kHz). The ZIP contents were not independently reverified in this pass;
no repeat conversion or FMV decoder investigation is requested.
Synthetic BIGF tests passed for accepted repeated anonymous entries and
a final member extending past the declared size but within physical data;
wrong magic, truncated data, overlap and invalid directory extent were rejected.

The root-file first pass is complete; remaining semantic model, motion,
audio and native-runtime audits are not complete. No game binary,
audio/video, or original assets committed or exported.
