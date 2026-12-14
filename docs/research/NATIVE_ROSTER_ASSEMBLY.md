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
The secondary head uses the available head composite.

### Appearance regression: 14 December 2026

In-game comparison screenshots for Goldberg and Scott Hall exposed a common
texture reconstruction error: the second kneepad disappeared, Hall had
missing hair, and Goldberg's shoulder tattoo was on the opposite side.
Three independent corrections apply to every preset, not named wrestler
exceptions:

- **Shared hair:** FLUFF.OVR 800E8A68 reads the hair texture selector at
  8010FB50 (menu index minus one, except zero). 800E792C–800E7990 writes it
  to the head descriptor and the separate hair descriptor when the native
  mesh ID is neither 0 nor 20. The latter PUP is in CAW_PSX.BIG, not the
  costume BIG. The resolver inserts the original shared `hair_0xx.pup`
  into region 2, decoding the original PUP palette and applying the preset recolour.
  Scott Hall's menu 14 -> native hair 13 -> texture 6:
  `hair130.v3o` + `hair_006.pup`. Native hair 0/20 do not receive invented
  separate hair textures; their scalp meshes are retained.
  The separate preset selector 39 also selects `bangs0xx.pup` at head
  descriptor 14 (800E7908). The shared source is loaded from CAW_PSX.BIG;
  Hall uses `bangs006.pup`, with the hair colour parameters.
- **Paired layers:** the original region 9/10/11 descriptors use flag
  0x80 on the second leg tattoo/kneepad. FLUFF 800EBC44–800EBC70 calls the
  horizontal reversal at 800E9A78. The RGBA candidate reverses the source,
  including alpha, before compositing; the preset selectors and colour
  parameters remain independent. The rear chest logo has flag 0x81 and
  is also reversed. This does not implement every special descriptor mode.
- **Arm routing:** the preview's two front-arm and two back-arm atlas
  destinations are swapped within their respective pairs, based on the
  supplied original-game Goldberg tattoo comparison. The texture pixels
  themselves are not globally mirrored; this is an empirical side-routing
  correction against the original front view, not a verified match-VRAM
  dump of every asymmetric costume.

The portable CPU diagnostic renderer shows Goldberg's tattoo on his
anatomical left, both wrestlers' kneepads and Hall's original hair from
front, side, top and back. Goldberg's unmodified bald scalp geometry is
opaque in the top and rear diagnostics; Rey Mysterio also uses the original
scalp mesh for his bald selection. The prior viewport-specific rear-head
report is not independently reproduced on the physical Windows GPU.
All 256 costumes pass the atlas/geometry/Vulkan-payload regression,
including 211 shared-hair selections, 45 scalp selections and 27 fringe selections. Hair UVs
are checked against populated source texels; scalp UV corners are opaque.
Both reported kneepad layers are verified against their own palette and
mirror operation. The atlas is still 256×256.

This is **not** a bit-identical reconstruction of the original indexed
shared CLUT, clothing length, remaining special descriptor operations,
secondary-head, or match VRAM upload state. The preview
labels this as candidate geometry and textures. No missing textures are
replaced by fictional artwork.

### Skin-tone regression: 14 December 2026

Booker T's original in-game red and white flame costumes have a consistent
skin tone. The earlier RGBA preview instead used light face and torso
textures with darker arms and hands. This is a palette-selection error,
not a Vulkan filtering or geometry fault.

- The original costume skin selector is preset byte 1. It selects an
  original 512-byte PAL in `CAW_DATA.BIG/skinpals.big`; Booker T (roster
  row 4) uses selector 6, `SKINT106.pal`, in all four costume slots.
- The `heads0`, `abs__0` and `abs__1` families share their primary 32
  indexed skin shades with `skint0`, `skint1` and `skint2`. Original
  descriptor offsets in FLUFF.OVR are 0x5d138, 0x5d2b0, 0x5d444 and
  0x5d558 (head, second head, front torso, back torso). Each pair
  targets palette start 1 with inclusive end 0x20. FLUFF
  800E8FB0–800E90F0 loads the selected PAL; 800EA198–800EA1AC
  copies that PAL during the skin-source processing before index remap.
- The original Booker T files `heads002.pup`, `abs__01a.pup` and
  `abs__11a.pup` have default embedded skin shades rather than the
  selected PAL. For example, local index 31 contains 0x4a9e in the
  source head palette but 0x1d93 in SKINT106. Applying the embedded
  palette to the detail layer previously overwrote the selected skin.
- The RGBA compositor and indexed diagnostic resolver now use the
  selected palette for the first 32 skin-detail entries. Preserve
  embedded green cutouts and entry 32 (0x0400 in the original sources
  using it), rather than copying unrelated PAL entries. Keep the
  existing near-black normalization. Do not change garment, tattoo,
  makeup, facial hair, or hair palette selection. This is not a
  wrestler-specific RGB tint and does not alter the source files.

This reproduces the selected skin shades within the existing RGBA
reconstruction; it is not a claim of bit-exact reconstruction of the
entire original shared CLUT, PS1 lighting, or all descriptor operations.
The regression validates the final atlas against original PAL words at
uncovered head and torso texels, including the extra detail index.

### Shared costume colour masks: 14 December 2026

The supplied rear views of Booker T's two yellow/green camouflage costumes
showed white/grey patches in the preview that were recoloured in-game.
Both use `pants041.pup` / `pants141.pup` (front / rear), with the same
25 primary source palette entries. The rear PUP has zeroes in its two
mask planes at entries 5, 8 and 20–24 that are nonzero in the front PUP.
Entries 10 and 18 are conversely present only in the rear masks. The
bright entries 20–24 alone cover 2,227 rear texture pixels. The earlier
per-PUP recolour both omitted these shades and computed inconsistent
brightness adjustments for the two sides.

Original processing evidence:

- FLUFF 800EC100–800EC320 remaps the source indices, skips the green
  transparency entries, compacts the palette and remaps each mask plane.
  Descriptor byte 2 is the inclusive last source index.
- FLUFF 800EB844–800EBA78 copies the source colours and mask planes to
  shared palette state (800EAF80 and 800EB034); subsequent region masks
  are merged without overwriting existing nonzero entries with zero
  (800EB07C–800EB0C8).
- FLUFF 800E82D8 / 800EC510 / 800EC58C select a shared palette bank and
  descriptor range for the colour operation. 800ECC5C averages the
  colours selected by the assembled mask before applying the
  brightness curve and target RGB. The recolour loop operates on the
  descriptor count of remapped entries; the extra local detail index
  does not automatically belong to that colour selection.

The preview now prepares colour masks for a whole costume before
compositing. Sources with the same costume colour selector, range size
and identical compacted source palette share their nonzero masks and
brightness calculation; source-local index maps are retained and
transparent entries are excluded. Separate selectors or incompatible
palettes are not merged. The same preparation feeds the indexed
diagnostic resolver. This is a guarded reconstruction of shared
colour-mask behaviour within the current RGBA atlas path, not yet an
exact simulation of every native CLUT-bank collision or descriptor mode.

The new regression reproduces the previous failure and verifies both
Booker T camo atlases against the independently merged original masks,
including 5,490 visible rear texels previously left without their local
mask. The original-disc roster audit checks 1,064 recoloured layers;
239 layers in 104 costumes (286,016 source texels) differ from independent
per-PUP recolouring. Compatible shared entries agree, source
transparency is preserved, and all 256 costume geometry/atlas/Vulkan
payload checks plus the previous skin-tone, hair and knee regressions
pass. All three texture filters still sample the same corrected atlas.
PS1 lighting and physical Windows GPU presentation are separate
verification tasks.

### Hair crown / interior UV gaps: 14 December 2026

User screenshots of DDP and Ric Flair from directly above show repeated
chevron-shaped slits through their crowns. The original V3O geometry is
present: the six offending triangles in each mesh have two incident
faces at each edge and all three V coordinates equal 127. Their common
`hair_002.pup` supplies the atlas tile x=0–63, y=64–127. In its final
row, x=12, 13, 23, 35, 36, 51 are transparent, whereas row 125 is opaque
throughout. The original mesh projects continuously when alpha testing
is disabled, and enabling alpha recreates the supplied slits. This is
not a missing V3O polygon or failed joint link.

The preview now detects interior hair triangles with UVs collapsed
onto that last row and a transparent texel anywhere in their U interval.
It moves the face's V samples to the nearest fully opaque interior
source row, within the observed eight-texel edge band. Geometry,
U coordinates, texture pixels, original disc files and noncollapsed
UVs are unchanged. Open-edge triangles (including Daffney's hair
strands), fringe, scalp, and other texture regions retain their
existing sampling. This is a guarded preview UV correction, not
evidence that the PS1 loader performs this exact adjustment.
All three filter modes share the same binary cutout sample, so the fix
also applies to bilinear and bicubic, without disabling transparency.

The original-disc audit found 332 corrected interior triangles in 58
of 256 costume slots at runtime slot zero, including `hair20.v3o`,
`hair30.v3o`, `hair230.v3o`, `hair250.v3o` and `hair260.v3o`. The
six collapsed crown triangles of DDP and Flair are corrected in
each costume; Madusa has the analogous fault with `hair_001.pup`.
All 768 runtime slot/costume combinations check the complete
affected UV intervals against source opacity and preserve geometry,
U coordinates, open-edge and noncollapsed UVs; 996 triangles are
corrected across these combinations. The correction occurs once in
native roster assembly, so direct Vulkan static models, CAT animation
and OBJ exports all consume the same face-local UVs and unchanged
256×256 atlas. These checks do not certify every possible intentional
hair cutout, PS1-specific sampling, or physical Windows GPU rendering.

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
costume and select **Preview linked move**. This uses the two original clip
records, independent body/hair models and separate 256×256 source atlases,
one common playback clock and the original decoded root tracks in shared
clip coordinates. The shorter clip holds its final frame until playback
restarts. No bounding-box separation is added. This is an authored-space
preview, not a reconstruction of runtime event synchronization, additional
contact constraints or role dispatch.

The files in DATA.BIG are collections: count, count 32-bit relative
record offsets, then records {ID, payload size, payload}. Native formats 5
and 6 have explicit section boundaries; event bytes are excluded
from key sampling. See the complete section analysis below. All supported clip frames are preflighted for
the selected model, yielding a fixed bounding envelope so camera depth and
initial scale do not change with the animation. The candidate pose updates
the selected wrestler's actual bound vertices at the native
2184-ticks-per-frame cadence (~30 Hz). Space toggles playback; Home returns
to the beginning. It loops using a monotonic clock and a persistent
host-visible off-screen Vulkan vertex buffer. Original UVs, triangle indices
and atlas are retained; no renderer or texture recreation per animation
frame. Direct presentation is also available for animated previews (see
the Direct Vulkan section). CAT event dispatch, match-space transformations,
exact PS1 screen-space link rendering, runtime offsets and collision remain
to be reconstructed.

### Root translation track

All 4,753 native clips have exactly three mode-1 channels: group 26, axes
0, 1 and 2. The other skeletal channels use separate rotation sampling.
SLUS_012.74 80047F38–80047F40 stores the arithmetic (sample >> 5) and
80048B20–80048B70 multiplies by 0xA1999, shifts right by 16, and stores
signed halfwords. The viewer exposes those three decoded original numeric
coordinates for each active clip in the animation window title. The
decoded XYZ positions are added to the candidate skeletal vertices after
local transforms and body scaling.

The complete-track audit verified 4,710 full root tracks, 388,845 readable
frame samples and 247 out-of-bounds frames in 43 mode-1 axis-2 streams that
request bits beyond the native clip's declared length in the final
frames. For example, JJ.CAT entry 489 has a native extent of 1,974
bytes and its Z stream needs 1,976 bytes for all 59 frames. Those
extra bytes belong to the following payload area, which is not
established as skeletal key data. The preview reports the root
coordinate as unavailable at any affected frame while retaining the last
readable position (zero only if no sample has yet been decoded), without
stopping rotation playback or interpreting trailing event bytes as keys.

The converted GAME.OVR code calls 80047454 at 800B4CE4, 800C8DBC,
and 800D7C54. The latter two callers use the decoded translation in
opponent-relative calculations; 800D7C70 rotates the output by the
opponent's orientation before the following position adjustment.
This confirms the root track's use in relative placement, but the
complete role dispatch, coordinate conventions, facing, state transitions,
and application rules still need runtime verification. The preview uses
authored XYZ (not the match-space query's actor-relative rotation/sign
convention) because the two clips already encode their initial facing and
separation. See the 14 December regression below.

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

## Complete CAT sections, prop motion and event tables

The earlier primary-only loader omitted a second section of 35 BASE.CAT
records. The source format-5/6 header byte +3 is the section count (SLUS
8004D2C4–8004D310); the halfword table at +4 supplies each section offset.
All 4,753 native payloads have one (4,718) or two (35) sections. Each
section header is:

| Relative offset | Size | Meaning |
|---|---:|---|
| +0 | 2 | Absolute end of compressed keys / start of event words |
| +2 | 2 | Channel count |
| +4 | 2 | Event count (accessor 8004C218–8004C280) |
| +6 | 2 | Frame count |
| +8 | 8 per channel | Original packed channel descriptor |

Section descriptor headers precede the compressed streams. Event records
are four little-endian halfwords, 8 bytes apiece. The next section's
compressed stream begins after the preceding section's event table.
The final event table reaches the payload end or is followed by two
bytes of CD CD alignment padding. All 4,753 original records satisfy
this structure exactly, with 25,065 event records across both sections.
The parser keeps the full payload and enforces the individual section
key boundary; no missing root or rotation key is filled from events.

BASE IDs 113–124 (baseball bat), 125–136 (box) and 137–147 (chair)
are precisely the 35 two-section entries, cross-referenced to
resources/unlocks/moves.csv. The second section has six channels,
three mode-1 translations and three mode-0 rotations. SLUS
8004E1A8–8004E274 explicitly iterates the sections, resolves a linked
object for section one (zero-based index), and calls the section-aware
transform sampler 80049C80. This identifies the auxiliary section
as the prop's animation, not another wrestler skeleton. Correct
attachment transforms still require the prop object setup path.
All 35 preserve the same event words in both sections, 76 duplicate
auxiliary event records in total. IDs 133 and 138 have different
primary/auxiliary durations; do not assume one common frame count.
34 prop sections sample successfully throughout their own durations.
BASE 120 (Bat Shuffle) references channel 6 in a six-channel section,
so its sixth channel has 26 unavailable samples. See
[CAT_PROP_ANIMATIONS.csv](CAT_PROP_ANIMATIONS.csv).

The roster window has **Export CAT CSV...**, which works even on records
that cannot render and requires no GPU. It exports one row per original
channel/frame and one row per event, retaining section, archive, ID,
ordinal, raw channel descriptor fields, timing-reference classification,
tick, integer decoder output, event words and status. Invalid samples are
blank with the exact decoder error; ambiguous header/nonbitmap references
are labeled decoded_candidate, rather than asserted to be correct poses.
Event types, parameter semantics and special event time codes are not
invented. The two-section data is available for prop-rendering integration,
but this patch does not yet draw those props.

### Timing-reference audit

The original resolver 8004B368–8004B3A8 reads the referenced channel's
18-bit offset, including zero offsets into the clip header. Audit flags:
1,092 header-offset references, nine references to nonbitmap streams,
and ten references to invalid channel indices, across 417 original
records (primary and secondary together). 130 directly assigned records
and 157 linked records have at least one such anomaly (sets can overlap).
The existing skeletal candidate decoder literally samples those bounded
header-backed references where possible; we do not yet know whether
the original runtime rewrites them or uses alternate data. A successful
sample is not evidence of authentic animation for these cases.
The roster preview now flags primary timing warnings, and
[CAT_TIMING_REFERENCE_AUDIT.csv](CAT_TIMING_REFERENCE_AUDIT.csv)
records every affected archive/ID/ordinal, occurrence counts and preset or
link membership. Nine primary clips still cannot be sampled throughout;
the additional invalid secondary reference does not affect the primary
pose. The 43 partial primary root tracks represent six distinct payloads
repeated across banks; no alternate correct payload of the same bytes
was located.

### Root position query

GAME.OVR 800C8D4C–800C8EA8 returns the actor position unchanged at time
zero. For nonzero time, it samples translation using 80047454, negates
X and Z as signed halfwords, and rotates by the inverse of
(actor yaw at +42h + runtime animation-object correction at +0Eh)
through SLUS 80043E58 / 80057FE0. It then adds actor position
(+38h/+3Ah/+3Ch), with signed halfword wrapping.
`cat_world_position_query` implements this isolated Q12 position-query
path, with synthetic zero-time, yaw, sign and wrapping tests. It is not
yet called to position linked wrestlers visually: the actual actor
state, runtime yaw correction, and role/attachment transitions have
not been reproduced. No arbitrary facing or contact offsets are used.

### Updated regression

The complete USA disc run still verifies the 4,418 assigned fields,
2,365 distinct wrestler clips, 4,459 linked fields, 256 costumes and
28,380 pose samples. Primary clip sampling totals remain 4,744 of
4,753, with 4,710 complete root tracks. New tests verify every section
and its events, the auxiliary section sample coverage, non-overlapping
key/event bounds, CSV output and timing-reference classifications.

### Weapon object lookup

The three multi-section CAT families are shared by many physical objects. See [arena and weapon object cross-reference](ARENA_WEAPON_OBJECTS.md) for the 170 gameplay definitions, 14 rooms, 52 placed interactive definitions and direct animation dispatch. This static mapping is not yet integrated into the native roster renderer.

## Live texture filtering — 14 December 2026

Open **Texture filtering (F4)** in the 3D preview menu. The non-modal window
offers three mutually exclusive radio buttons:

- **Nearest Neighbour (Original / unfiltered)** — default for every newly
  opened preview; samples the original texel without smoothing.
- **Bilinear** — interpolates four neighbouring texels.
- **Bicubic** — separable 4×4 Catmull–Rom interpolation (16 texel taps).

The window title and 10-second benchmark identify the current mode. The selection is retained through
viewport resize, direct/off-screen switching, and texture visibility changes.
It does not change the disc, save file, OBJ/MTL/PNG export or 256×256 per-wrestler
atlas. Animation and linked-clip comparison use the same draw-time mode.
The new DLL records filter bits alongside the picking flag in the existing
68-byte push constant; switching does not re-upload texture/geometry or
restart playback. Every filter tap is clamped to the selected atlas material
rectangle, and the shader preserves the original nearest alpha mask while
interpolating premultiplied colour to avoid transparent-pixel colour fringes.
Bicubic may cost more GPU time than the other modes.

The updated full Windows package includes `mesh_filter.frag.spv`, deliberately
separate from the legacy shader, and the DLL export
`wcw_vk_set_texture_filter`. Old packages retain nearest and bilinear through
the previous rebuild path; Bicubic requires the updated DLL and shader.
The portable `texture_filter_test` checks enum, cycle and flag wiring.
`python native/vulkan/filter_smoke_test.py --cpu-only` checks cubic
coefficients, distinct modes and material-edge/cutout behaviour.
To verify real GPU sampling and repeated live switches in both static and
animated sessions, run the same script with the full path to the packaged
`WCWVulkanRenderer.dll` instead of `--cpu-only`. This synthetic test needs
no original game data; it compares readback to the numerical reference.


## Separate viewer control windows — 14 December 2026

Each assigned function key opens its own modeless tool window, also
available from the preview menu. Opening a window does not change a
setting. Existing windows are reused; closing one hides it without
discarding settings. Shortcuts also work when an owned panel has focus.

| Shortcut | Window | Controls |
| --- | --- | --- |
| F2 | Renderer | Direct Vulkan (default) or Off-screen for both static previews and CAT playback. |
| F3 | VSync | On/off, effective in Direct Vulkan only. |
| F4 | Texture filtering | Original nearest neighbour, bilinear, bicubic. |
| F5 | Benchmark | Explicit start/stop, ten-second results in the same window. |
| F6 | Camera controls | Translation, yaw, pitch, roll, zoom, compass directions, reset. |
| F11 | Display | Windowed or borderless fullscreen. |

F1, F7–F10 and F12 are unassigned. The existing camera keys, numeric overlay
shortcuts, T for textures and Space/Home for CAT playback are unchanged.
Direct rendering cannot display the GDI overlays; selecting an overlay
returns to the off-screen path. An unavailable Direct renderer falls back
to off-screen, reflected in the Renderer window. Escape cancels an active
benchmark. F5 no longer starts a benchmark automatically.


## Direct Vulkan CAT animation — 14 December 2026

Both static models and CAT playback now request Direct Vulkan by default.
F2 selects either Direct or Off-screen; VSync (F3), live texture filtering
(F4), benchmark (F5) and the camera/display tools continue to work in both
paths. Direct presents into the Win32 swapchain instead of copying every
rendered RGBA image back to the CPU and blitting it with GDI.

The Direct animated session keeps the original triangle-corner vertex
order, including coincident corners and UV seams; static-only vertex
deduplication and fetch reordering are disabled for CAT geometry.
All presentation slots share the mesh index buffer, atlas and pipeline.
Each in-flight slot has its own host-visible vertex buffer, retaining the
same material/UV attributes, and receives the newest CPU-decoded pose only when needed, after
its submit fence has completed. Unchanged poses reuse the uploaded data.
There is no per-pose queue-idle wait or image readback in Direct mode.
The editor uses two in-flight slots; the DLL accepts one, two or three.

The additive ABI-1 export `wcw_vk_create_direct_animated_buffered` creates
the new path, and the existing `wcw_vk_update_positions` updates it.
Off-screen animation remains supported, including with an older DLL that
does not export the new constructor. On Direct initialization failure,
the preview falls back to off-screen and exposes the reason in F2.
Resize defers rendering until the swapchain is rebuilt; a presentation
failure triggers one recreation attempt before falling back. Animation
time, pause state and filter are preserved across rebuilds. Existing GDI
overlays still require off-screen rendering.

The GPU-independent frame-slot regression exercises every supported
slot count, independently positioned seam corners, invalid pose rejection,
latest-pose updates and paused-frame reuse. The optional original-disc `direct_roster_pose_test` checks decoded WCM
corner order and CAT vertex updates for all 256 costumes and a linked
two-wrestler comparison. The Windows package build also verifies both new and existing exports without requiring a GPU.
For a real Windows GPU presentation smoke test, run:

```powershell
python native/vulkan/direct_animation_smoke_test.py native-package/vulkan/WCWVulkanRenderer.dll
```

This synthetic test exercises 1–3 slots, VSync on/off, repeated/changed
poses, all three texture filters and the lack of image readback. It must
be run on a Windows Vulkan GPU; build and CPU tests alone do not establish
visual correctness or frame rate on the target machine.

## 14 December 2026: linked placement and Southern Thunder texture regression

User comparison recordings of Rocker Dropper exposed two independently
decoded wrestlers that never grappled. The earlier preview deliberately
ignored root translations and injected an X separation equal to the two
animation envelopes plus 15% of their height. This made genuine links
look disconnected. The new preview removes this offset, preflights each
bounded root stream, applies each clip's decoded X/Y/Z to its posed
vertices, and takes the union of the translated envelopes. Its single
and dual-character Direct/off-screen paths share the same pose source.
Pause, seek and loop use the same frame table; missing tail coordinates
are explicitly marked unavailable and held.

Evidence from the original USA disc, Custom E (row 16), ZE.CAT IDs
236/237 (Rocker Dropper), both 169 frames:

| Frame | Attacker root XYZ | Defender root XYZ |
|---|---|---|
| 0 | -11,302,0 | 0,302,323 |
| 112 | 50,313,121 | -31,302,333 |
| 126 | 50,50,50 | 30,80,313 |

At frame zero the translated feet share approximately Y=-33 and the
front/rear extents overlap; all 169 paired frames match independently
decoded local geometry plus the original root vectors. No arbitrary
distance, desired-contact adjustment, or opponent rotation is injected.
This verifies the available coordinate data and initial spatial envelope,
not every hand/body contact or original PS1 gameplay event. Jarrett
Stroke 266/267 is also tested with different costumes/body models.

Southern Thunder row 16 slots 0 and 2 select SHIRT=NONE and SHIRT EDGE=RAGGED.
Their actual costume inventories contain ripsh001/101/201/301 PUPs.
White source entries are masks, not apparel: FLUFF descriptor flags 2
(torso) and 3 (sleeves) dispatch to 800EB460 and 800EB624/800EB584,
which clear index pixels rather than painting white. The old RGBA
overlay exposed white mask pixels on waist and fingertips. The new
preview retains the composite before the shirt and reveals that
underlayer wherever the original mask cuts the shirt. Sleeve start row
uses the native clothing length/boundary tables (boundary minus 20).
With no shirt there is nothing to cut. Slot 1 actually selects a plain
tank (selector 13), so a white back garment visible in the original
recording is not an error by itself. It is kept outside mask cuts.
This RGBA approximation is not a complete shared indexed CLUT pipeline.

Regression evidence: the previous code fails both the synthetic
linked-position equality and the real shirtless Southern Thunder
atlas-equality tests. Corrected code checks both shirtless presets and
the tank (1,506 restored and 4,270 retained garment pixels). All 256
original costumes pass visual-data structural tests, including the
prior hair, kneepad and skin palette regressions; 28,380 assigned
animation poses and 4,459 linked references pass. All 4,753 root tracks
are audited (4,710 complete). 4,744 skeletal clips decode, including
383,993 additional frame samples. Direct upload regression exercises
519,006 native triangle corners across 256 costumes, 768 samples,
plus 3,930 corners/3 samples for a linked pair. This is CPU-side
verification; physical Windows Vulkan playback and match-event
dispatch are still outstanding.

Custom D (row 15), all four costumes use FACE selector 98 (GIRL NEXT
DOOR), FACE source face_162.pup, female skin selector 11 (SKINT10B.pal);
hair varies between menu 28 (LONG PONY F) and 22. The supplied recordings
do not show Custom D. A perceived resemblance to a screen actress
does not establish the identity of the face source or an intended
character attribution. No such attribution is encoded in these selectors.
