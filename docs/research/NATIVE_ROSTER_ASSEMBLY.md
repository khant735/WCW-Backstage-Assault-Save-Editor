# Native roster geometry, atlas and CAT preview

The **Roster Previewer** now reads the original USA disc, selects a wrestler and
costume, and resolves the original body and hair V3O files. Use **Preview 3D** or
**Export OBJ/MTL/PNG**. The exported PNG and the Vulkan roster atlas are both
256×256. No disc assets are bundled. The export contains separate body and hair
groups within the combined OBJ.

## Model selection and assembly

- SLUS_012.74 8001A754 selects `caw%d%d.v3o` and `hair%d%d.v3o`.
- GAME.OVR 800B2BD4–800B2BD8 supplies body +0x481 and hair +0x485; FLUFF.OVR
  800BD5B0/800BD8D4 use the same converted IDs. The second digit is the runtime
  wrestler slot, **not** the costume index. Body variant is slot + 3 when bit 2
  of the word at 80095EB8 is set; hair slot is unchanged. Normal slots 0–2 and
  alternate slots 0–1 exist in the USA MOD3D.BIG.
- SLUS 80019FE8–8001A350 combines geometry group by group. The preview preserves
  primary triangle/quad connectivity with rebased vertex indices and the original
  26 local skeletal groups, including the actual hair ID 0 model.
- 8001A020–8001A0FC adjusts matching normals; the matching normals and
  character-specific runtime skeletal offsets remain outside the candidate.
  Bind pose uses the existing original hierarchy/offset and Q12 trig implementation.
- V3O header +0x0A contains the link count and +0x30 points to its 8-byte
  records: source vertex LE16, companion vertex LE16, source weight LE32
  (0–128). All 35 USA CAW body mesh variants have 53–56 links, 1,925
  records total. No source/companion index overlaps or invalid weights were
  found. The original loader at 8001A884–8001A8AC calls 8001AA08 to
  initialize the companion in its own coordinate frame:
  `Rcompanion^T * (Rsource * Vsource + Tsource - Tcompanion)`.
- The render path at 80044D70–80044E08 reads both projected points and
  overwrites the source's screen X/Y with
  `source + (companion - source) * (128 - weight) / 128`.
  The original uses fixed-point GTE projection and signed 16-bit coordinates.
  The native 3D preview now rebases both linked indices, initializes the
  companion using its candidate bind transforms, and uses the same weights
  to blend the resulting world-space vertices before orthographic Vulkan
  projection. This is a seam correction, not pixel-identical PS1 projection.
- The 185 raw-index secondary triangles per body mesh match primary
  triangle topology exactly (6,475/6,475 across all 35 variants); they
  must not be appended as additional faces. The candidate keeps each
  primary triangle once and retains the secondary packet count for analysis.
- The model selector honors the verified native appearance and cheat conversion
  when passed a flag word. No new cheat UI or save-file mutation is introduced.

## Texture path

Primary packets use the original runtime slot's 8-bit tpages (b8/b9, ba/bb,
bc/bd), independent CLUT pairs (4020/4060, 40a0/40e0, 4120/4160), and their UVs.
A page-relative offset of 128 pixels maps the second page to the same 256-wide
atlas. The RGBA compositor uses original skin PAL and costume PUP sources and
the twelve captured CAW upload rectangles, including the split head uploads.
The secondary head uses the available head composite. This is **not** a
bit-identical reconstruction of the original indexed shared CLUT, clothing
length/mirror/recolor/secondary-head, or match VRAM upload state. The preview
labels this as candidate geometry and textures. No missing textures are
replaced by fictional artwork.

## Animation

Opening the disc loads the CAT catalogue automatically; the **Load CAT
catalogue** button remains available if a retry is needed. **Assigned moves
(preset)** is the default archive filter. Selecting a wrestler reads their
actual two-letter CAT bank from their wrestler.pch row and lists their distinct
assigned move IDs, original move names, animation codes and record ordinals.
The raw archive filter remains available for shared, unused, unassigned and
variant clips. Changing costume does not change the preset move bank.

The USA wrestler.pch has a 64-row table (508 bytes per row), 154 LE16 assignment
fields from row +42 and one extra field at +494. IDs 0 and 65535 do not define
assigned moves. The 557-entry move table begins at 0x9654, with 28-byte records
and string pointers relative to 0xD344. The four LE16 link fields at record
+14/+16/+18/+20 are resolved against the currently selected clip bank and
BASE.CAT. Every matching record is shown, rather than choosing an arbitrary
payload from a different wrestler's bank.

Choose **Preview CAT** for one wrestler or choose a linked clip, opponent and
costume and select **Compare linked clips**. This uses the two original clip
records, independent body/hair models and separate 256×256 source atlases,
one common playback clock and a fixed side-by-side layout. The shorter clip
holds its final frame until the comparison restarts. It is explicitly a
diagnostic comparison, **not** a reconstruction of the original grapple's
contact offsets, event synchronization or role dispatch.

The files in DATA.BIG are collections: count, count 32-bit relative
record offsets, then records {ID, payload size, payload}. Native formats 5
and 6 have their own internal length; trailing payload bytes are excluded
from the skeletal decoder. All supported clip frames are preflighted for
the selected model, yielding a fixed bounding envelope so camera depth and
initial scale do not change with the animation. The candidate pose updates
the selected wrestler's actual bound vertices at the native
2184-ticks-per-frame cadence (~30 Hz). Space toggles playback; Home returns
to the beginning. It loops using a monotonic clock and a persistent
host-visible off-screen Vulkan vertex buffer. Original UVs, triangle indices
and atlas are retained; no renderer or texture recreation per animation
frame. Direct presentation remains available for static previews only.
CAT event data, applying root translation in match space, exact PS1
screen-space link rendering, runtime offsets, collision, and original
paired-opponent positioning remain to be reconstructed.

### Root translation track

All 4,753 native clips have exactly three mode-1 channels: group 26, axes
0, 1 and 2. The other skeletal channels use separate rotation sampling.
SLUS_012.74 80047F38–80047F40 stores the arithmetic (sample >> 5) and
80048B20–80048B70 multiplies by 0xA1999, shifts right by 16, and stores
signed halfwords. The viewer exposes those three decoded original numeric
coordinates for each active clip in the animation window title. The
source/root decoding is separate from the fixed in-place candidate pose.

The complete-track audit verified 4,710 full root tracks, 388,845 readable
frame samples and 247 out-of-bounds frames in 43 mode-1 axis-2 streams that
request bits beyond the native clip's declared length in the final
frames. For example, JJ.CAT entry 489 has a native extent of 1,974
bytes and its Z stream needs 1,976 bytes for all 59 frames. Those
extra bytes belong to the following payload area, which is not
established as skeletal key data. The preview reports the root
coordinate as unavailable at any affected frame without stopping
valid rotation playback or interpreting trailing event bytes as
translation keys.

The converted GAME.OVR code calls 80047454 at 800B4CE4, 800C8DBC,
and 800D7C54. The latter two callers use the decoded translation in
opponent-relative calculations; 800D7C70 rotates the output by the
opponent's orientation before the following position adjustment.
This confirms the root track's use in relative placement, but the
complete role dispatch, coordinate conventions, facing, state transitions,
and application rules still need runtime verification. The comparison
therefore displays both root tracks and retains a deliberate side-by-side
layout instead of claiming authentic contact placement.

## Verification

Portable tests require no game assets: `roster_model_test` and
`roster_cat_test`. Both also accept a path to a user-owned USA BIN/CUE.

Original USA disc regression:
- 875 body/hair/slot/detail combinations decoded and assembled. The 35 body
  variants contain 1,925 validated links and 6,475 duplicate secondary
  triangles. A synthetic bind and animated link test verifies the source
  weight and companion initialization.
- 256/256 roster costumes produced primary geometry, RGBA 256×256 atlas and
  Vulkan mesh payload; OBJ round trip and PNG size checked.
- 395 CAT containers with 4,757 records: 4,753 native format-5/6 candidates,
  one empty and three other records. 4,744 complete clips sampled, 4,738
  with measured vertex motion. Nine unsupported timing references: BASE IDs
  37, 44, 111, 113, 120, 122, 131, 142 and IDLE ID 37. The application reports
  an error on those clips rather than generating invented motion.
  The original timing resolver at 8004B2A4–8004B3A8 reads a bitmap
  reference from the header byte (low bit clear, index = byte >> 1).
  In several affected format-6 clips that index exceeds the 63 declared
  channels (e.g. BASE 37: channel 44 references 78; BASE 131: channel 53
  references 103). BASE 122 has an empty referenced key map. These are not
  correctable merely by clamping the index. A runtime trace is needed to
  establish whether the game rewrites those records, bypasses the affected
  channels or uses some other state. None is an assigned wrestler clip or
  a linked clip of an assigned move. No replacement animation is selected.

- The original preset table provides 4,418 populated assignment fields,
  2,365 distinct wrestler/animation records, and 4,459 direct linked-field
  occurrences. Each linked field resolves to exactly one record in the
  selected wrestler's bank or BASE.CAT.
- The expanded regression builds all four costumes per roster entry and
  samples first, midpoint and last assigned-animation frames (28,380 poses).
  It also checks the Stroke / Stroke defense link with two different models,
  distinct source atlases, matched comparison vertex counts, and a Vulkan
  upload payload. Portable tests exercise the table parser without game data.

The regression checks CPU decoding, geometry, texture placement and Vulkan
upload payloads. It is not a visual validation against the original game or
an actual GPU playback benchmark. Windows Vulkan UI compilation is verified
separately by CI; runtime display still requires a supported physical GPU.
