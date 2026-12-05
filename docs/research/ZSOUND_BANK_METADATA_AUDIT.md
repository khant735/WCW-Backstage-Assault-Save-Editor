# ZSOUND.BIG — EA bank metadata audit

Status: RAW_AUDIO_BANK_METADATA_VERIFIED. This is a read-only metadata
audit, not an audio decoder or playback test.

```sh
python tools/ea_bank_metadata_audit.py "/path/to/WCW Backstage Assault (USA).bin"
```

## Source and scope

The supplied disc's ZSOUND.BIG SHA-256 matches the existing tracker:
`b049ba16c0a8273b6fce662ebb74bf9a183dfeb54f66900a7012830a8b0a412f`.
All 1,172 directory entries retain their physical extents and ordinals.
There are 1,126 BNKl banks, 41 SSF records, one MIDx, one CRDl, two
records beginning with little-endian 0x24, and one with marker FFFF1002.
The 46 non-bank records are not semantically decoded here.

## Verified bank structure

Every BNKl bank has version 4 and its declared header and payload sizes
sum exactly to the enclosing member size. The 5,633 slots comprise 3,779
zero relative pointers and 1,854 populated entries. All populated entries
resolve to distinct, word-aligned PSX PT headers within their own bank
header areas. There are 644 banks with zero at header offset 0x10 and
482 with 0xFFFFFFFF: preserve both values; no native meaning assigned.

All 1,854 first sections contain a declared sample count and first-channel
offset inside the member payload area. The counts range from 252 to
140,504 samples. 1,842 first sections end at FF and twelve at FE;
the latter are subsection boundaries, not proof of complete parsing.

## Explicit sample rate tags

| Sample rate (Hz) | Populated first sections |
|---:|---:|
| 8000 | 3 |
| 10077 | 10 |
| 11025 | 251 |
| 11050 | 3 |
| 14000 | 4 |
| 15000 | 6 |
| 16000 | 1470 |
| 18000 | 2 |
| 32000 | 2 |
| 37800 | 1 |
| 44100 | 5 |
| Omitted | 97 |

The public vgmstream EA variable-header implementation treats omitted
PSX rates as 22050 Hz and omitted channel count as mono. Under that
reference interpretation, the 97 omitted rates use 22050 Hz and 1853
first sections are mono; one explicitly declares two channels.
No first section declares a codec or loop start/end explicitly.
The reference PSX default is VAG/PS ADPCM, but the samples, loop flags,
secondary sections and actual mixer behavior were not decoded or tested.

Reference (public generic EA format metadata conventions):
https://github.com/vgmstream/vgmstream/blob/master/src/meta/ea_schl.c
The verifier independently checks fields and bounds on the supplied
source; it does not implement sample decoding or emit game audio.

## Validation and remaining scope

The original bank pass succeeded. Synthetic metadata-only tests reject an
invalid version, out-of-bounds pointer, invalid PT marker, oversized tag,
out-of-bounds channel offset, inconsistent payload length, and invalid
termination. No audio assets were extracted, regenerated or committed.
Native event IDs, SSF/sequence semantics, secondary PT sections, actual
audio playback and codec equivalence remain unverified. The reconstructed
hash stays blank. No application/runtime behavior changed.

FMV and FMV1 conversions are completed per user confirmation (the two
WCW_FMV_H264_MP3_320 ZIPs); ZZZZZZZZ.PAD is excluded from further research.
