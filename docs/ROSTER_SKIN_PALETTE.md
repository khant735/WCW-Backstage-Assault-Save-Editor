# Roster Previewer native skin palette lookup

The roster native resource inspector, manual texture placement and saved
binding restore previously decoded raw PUP palettes without selecting the
original skin base. This change is scoped to the roster native-disc path;
the standalone viewer and general asset decoders remain unchanged.

Evidence from the Big Sexy RAM overlay and original CAW_DATA.BIG:

- Preset records are 246 bytes per costume. Byte 0 is the body selector
  (native 800E8AB4 uses the 8-entry table at 8010FB70: 0,0,0,0,0,0,1,1);
  byte 1 is the skin selector. The native routine at 800E87C4 selects
  skint_01.big or skint_02.big, and 800E8FB0 formats skint1%02X.pal.
- The selected palette is a 512-byte little-endian BGR555 payload. Native
  800EA194–800EA1AC invokes 800EB0FC to replace the skin-source PUP palette
  before remapping. Do not replace the entire palette of a clothing PUP.
- The eight original skin PUPs contain indices 0–31. The layer descriptors
  at 8010FAC0 have 25-byte entries, giving the family-to-skin-base
  associations in roster_skin.py. At 800EC1B4–800EC1C8, 03E0 and 83E0 are
  remapped to transparent index zero; near-black entries become 0421.
- Individual costume layers are previewed over the corresponding skin base
  only if the descriptor family and dimensions establish a unique match.
  Other images retain the raw palette. This does not reconstruct the full
  native layer order, masked recolour arithmetic, geometry associations or
  final GPU CLUT, and does not modify existing local exported OBJ/PNG files.

Validation on the original local CAW_DATA.BIG: all 64 original 984-byte
costume records exactly match the bundled preset database. All 256 costume
slots resolved an existing 512-byte palette and eight valid skin PUPs.
Booker T and Stevie Ray use SKINT106.pal, Norman Smiley SKINT103.pal,
and Jeff Jarrett and Kevin Nash SKINT101.pal, in all four slots.
The selected SKINT101 first 32 palette words were previously verified against
indices 1–32 of captured final CLUTs. No original archive or game assets
are added to this repository.

Automated tests cover original preset selectors, synthetic palette and
transparent-layer composition, preservation of opaque non-skin pixels,
unknown/ambiguous families, costume switching, body bank selection,
saved profile restoration and unchanged generic PUP decoding.
Full rendered Booker T / Norman Smiley comparison requires their original
costume archive and a matching native geometry/atlas binding.

## Ordered layer composition follow-up

The original fix composited each costume PUP independently over the skin base.
That could show the correct skin tone yet lose facial hair, eyes, shirt logos,
or other layers that were applied to the same body texture in-game.

The native layer-table pointers at 8010FAC0 identify 12 descriptor groups:
two head variants, one separate hair texture, torso front/back, four arm
regions, two leg regions and the feet. The stock costume archive sequence
contains the head group once and omits inactive entries. The new matcher
consumes archive occurrences in native descriptor order (rather than
deduplicating filenames) and uses the preset's left/right arm tattoo selectors
for the otherwise ambiguous repeated tattoo groups.

All 256 costume directory sequences (4,241 PUP occurrences) in the original
disc index yield one unique partition; the four ambiguous cases are resolved
by matching tattoo suffixes to preset bytes 26/27. The test reads all split
index files and sorts by the actual archive ordinal. This verifies ordering
against the disc inventory, not final texture pixels.

The native resource inspector now opens on **Composited body regions**.
Each region starts with its selected skin PUP, then composites its ordered
costume layers with green sentinel pixels revealing the preceding layer.
Bare limbs are included; separate hair has no skin background. Individual
PUP diagnostics remain available. Existing native placement profiles resolve
their old costume-layer references to their complete region without changing
stored coordinates; new region profiles validate a hash covering the
contributing original assets, palette and preset. If the region cannot
be uniquely resolved or the layer dimensions conflict, report the problem
rather than inventing a full composite.

Limitations: special cutout/mirror operations and masked recolours still
need exact reconstruction. For example, Booker T's preset 1 contains
non-default pants parameter tuples E7 FF 00 5B and FF F7 00 4D, while
Norman Smiley's preset 1 contains CE 00 00 A8. The ordered preview does
not yet apply those recolours. The native mask code at 800EC58C and
800ECC5C and brightness helpers 800EC658–800EC820 must be verified against
actual original costume PUPs plus matching runtime CLUTs. No visual
pixel-for-pixel result for either wrestler is claimed.

## Shared face paint and masks

Preset byte 5 (group 5, MASKS / PAINT) selects `masks0%02X.pup`.
The 24 painted/masked stock costume slots all omit the selected PUP from
their COSTUMES.BIG member lists. Every selected file exists in the shared
CAW_PSX.BIG index. The lookup inserts the original shared member after
the preceding head layers and before any subsequent pants, hair, blood,
headband, glasses or bangs layers, following the masks0 native descriptor.
Selector zero leaves the costume inventory unchanged.

Examples (costumes numbered from 1):

| Wrestler | Costume | Shared PUP |
| --- | --- | --- |
| Sting | 1 / 2 / 3–4 | masks001 / masks002 / masks003 |
| Vampiro | 1–4 | masks004 |
| La Parka | 1, 3 / 2, 4 | masks006 / masks023 |
| Rey Mysterio | 3–4 | masks005 |
| Booker T | 1–2 | masks022 |

The indexed test exercises every stock preset, checks each shared name,
and confirms a unique native head partition after insertion. A synthetic
PUP test checks selector switching, transparent paint pixels, layering
before hair, missing-member reporting, and unaffected unpainted costumes.
The shared archive's actual pixels are not available in the current test
environment; special mask recolour/cutout operations remain unverified.
Pre-fix saved composite head bindings for affected costumes need to be
re-saved because their dependency hash now includes an additional source.

## Native face-paint colour parameters

The shared face paint texture is not necessarily the final colour. Group 5
uses three four-byte colour tuples at preset offsets 0x40, 0x44 and 0x48.
Booker T costumes 1 and 2 select masks022.pup and have the first tuple
FF DE 00 39; the remaining two contain the serialized default marker
94 10 10 00 (converted to zero by the existing preset importer). Sting's
four slots and Vampiro's four slots use default tuples.

The two head descriptors at 8010ED07 / 8010EE7F reserve 25 source palette
entries at offset 0x6E. The face paint preview now interprets PUP mask mode
and the three 256-byte mask tables. The native palette preparation at
800EC100 remaps the palette and masks, skips the green sentinel, and
promotes near-black. The reconstruction performs equivalent operations
in original source-index space, keeping original transparency.

800ECC5C computes mean luminance of a selected mask using 29R+60G+11B
divided by 100, with 5-bit channels expanded by shifting left three.
It uses the inverse brightness curve at *8010FE44 to calculate the
signed luminance offset. 800ECB00 scales the requested RGB by the
adjusted source luminance divided by 255; 800EC748 / 800EC6C8 / 800EC6F0
apply the fourth tuple byte's non-linear brightness function. Output is
quantised to BGR555. Zero tuples restore the original source colours
under their masks (800EAFD0). Unmasked colours and transparency are
preserved; later masks override earlier ones. This was initially restricted to
face paint; the roster-only clothing extension is described below. The generic
PUP decoder remains unchanged.

Verification: the reconstructed forward and inverse 256-byte brightness
tables exactly match the Big Sexy RAM capture (80113658 and *8010FE44).
100 deterministic synthetic 25-entry masked palettes matched the result
of executing the original arithmetic routine at 800ECC5C and its
helpers, including 50 with Booker T's actual tuple. Regression tests
check original preset selection, these table hashes, synthetic MIPS
output, default masks, transparency, unmasked colours and head
composition. The original CAW_PSX.BIG payload is unavailable in the
current workspace, so Booker T's final rendered pixel colours are not
independently verified against gameplay. The derived binding hash for
heads using non-default face paint now includes a recolour version;
such previously saved bindings must be re-saved once.

## Native costume clothing colour parameters

The stock preset table stores independent colour tuples for clothing and
accessory groups. The native group-to-descriptor table at 8010FAF0 contains
42 entries; the descriptor pointer table is at 8010FAC0. The serialized
group mapping in resources/group_mapping.csv supplies the colour tuple
offsets and counts. The source palette count is descriptor byte 2, not
the full 256-entry PUP palette.

| Layer family | Preset group | Tuple offset | Tuple count | Source count |
| --- | --- | --- | --- | --- |
| Shirt front/back/sleeves | 13 | 0x74 | 2 | 32 |
| Shirt leg sections | 13 | 0x74 | 2 | 25 |
| Pants | 28 | 0xC0 | 3 | 25 |
| Jacket front/back/sleeves | 14 | 0x7C | 3 | 32 |
| Jacket leg sections | 14 | 0x7C | 3 | 25 |
| Boots | 38 | 0xEC | 2 | 25 |

The same mapping covers the other recolourable native families, including
hair, head accessories, tattoos, gloves, armbands, belts and kneepads.
Shared left/right tattoo and kneepad occurrences are resolved using native
region order and preset selectors; a single ambiguous occurrence is not
assigned conflicting colour tuples. Only the front chest logo has a
corresponding colour tuple.

Original preset examples (costumes numbered from 1):

| Wrestler / slot | Texture members | Non-default tuples (hex RGB + brightness) |
| --- | --- | --- |
| Hulk Hogan 4 | tshir009 / tshir109 | FF E7 00 99 |
| Hulk Hogan 4 | pants022 / pants122 | FF E7 00 99 |
| Sting 4 | pants038 / pants138 | 00 E7 39 80; CE 00 00 2F; 00 EF 29 6A |
| Sting 3 | pants038 / pants138 | FF C6 00 B1 (mask 2); 21 63 DE 95 (mask 3) |

The per-layer roster preview now uses these tuples in the native mask
arithmetic, preserving green transparency, default masks and original
source bytes. The included inventory tests check selected group/family
mappings across all 256 stock presets and all 4241 indexed costume members.
Synthetic indexed-PUP tests use the actual Hogan and Sting preset tuples,
check the 32 versus 25 source-entry bounds, front/back region composition,
individual layer diagnostic colours, and isolation between costume slots.

This is a per-layer reconstruction, not an exact shared GPU CLUT
simulation. The original game can share palette ranges between layers;
special cutouts and cross-layer CLUT interactions are not yet reproduced.
The original COSTUMES.BIG and CAW_PSX.BIG texture payloads are unavailable
in the current test workspace, so final rendered colours have not been
compared pixel-for-pixel against gameplay. Newly recoloured region bindings
include a new version marker and must be re-saved if previously stored.

## Rear-leg lettering orientation (standalone preview)

Reported examples in the original disc index:

| Wrestler | Slots (1-based) | PUP | Ordered region |
| --- | --- | --- | --- |
| Scott Hall (51) | 1, 2 | pants107.pup | Legs back |
| The Franchise (53) | 1, 2 | pants144.pup | Legs back |
| Hulk Hogan (29) | 2 (Hollywood) | belts102.pup | Legs back |

All five indexed occurrences match the selected pants/belt selectors and
belong to native descriptor region 10. The source descriptor records for
pants1 (0x8010F727) and belts1 (0x8010F808) have operation byte 3 equal to
zero: they do not request native per-layer horizontal mirroring. The native
0x80 operation bit is interpreted at 0x800EBC44 and 0x800EBDBC; the functions
0x800E9A78 and 0x800EB1F4 reverse rows for the respective mirror operations.
That operation is distinct from presenting a finished rear-facing texture
as a readable 2D image. In the supplied Jarrett nWo VRAM capture, the front
torso logo reads normally; there is no evidence for a global texture flip.

The reported backwards lettering motivates horizontally mirroring the entire
rear-leg region for standalone viewing, after composition, rather than
flipping individual layers before their compositing. Individual rear-leg
PUPs and the corresponding skin base receive the same view transform.
There is a user-controlled Mirror horizontal checkbox on every roster
texture preview; disabling it reveals the native atlas orientation.
The native atlas compositor, saved binding hashes, exported assets and UV
coordinates remain unmodified. This does not implement the separate native
0x80 layer operations, change the 3D mesh, or claim an exact GPU reconstruction.

Regression coverage checks the original inventory for the five reported
occurrences, asymmetric synthetic PUP rows, front versus rear, reversible
view transform, and unchanged atlas pixels. The reported costumes' actual
PUP pixel payloads are not present in the current test workspace. The
rear-leg reading orientation is based on the user's reported visual evidence
and should be confirmed on the mounted original disc.
