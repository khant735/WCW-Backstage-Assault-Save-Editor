# Booker T — experimental remastered texture atlases

Generated 14 December 2026 from the two user-provided texture layouts. This is an optional replacement-art experiment, not an alteration to the original disc assets or a new game build.

| Folder | Texture size | Intended use |
| --- | ---: | --- |
| `256/` | 256 × 256 RGBA PNG | Original atlas dimensions; PC preview testing |
| `1024/` | 1024 × 1024 RGBA PNG | Enhanced PC preview texture |

Both folders contain `Booker T Red.png` and `Booker T White.png`. Back up the original exported PNGs, then copy the desired variant beside the matching exported OBJ and MTL, using the same filename. The original `map_Kd` material reference will resolve the replacement without edits to the mesh or normalized UVs. Do not replace the game disc textures with these PNGs.

## Changes
- More natural skin colouring and muscular detail, period-inspired face, short hair, moustache, and white nasal strip.
- Red and white tights redesigned with higher-contrast yellow/red/black flames; improved gloves and boot detail.
- Packed the bare arm region from the generated white atlas into the red atlas to correct erroneous boot artwork on shoulders.
- Matched the original RGBA alpha masks exactly at 256×256 and with 4× nearest-neighbour replication at 1024×1024.
- No shoulder tattoo was added because its presence in the target period was not verified.

## Validation and limitations
- Checked both supplied OBJ layouts (644 faces each) with a standalone UV rasterizer; front/rear T-pose and face closeups at both sizes were reviewed.
- Normalized UV coordinates and geometry are unchanged. The files are replacement PNGs, not encoded PUP/PSH/CLUT assets.
- Facial likeness, hairstyle, flames, gloves and boots are artistic interpretations, not pixel-exact historical reconstructions. Some body seams and low-polygon geometry are still apparent.
- The Windows native Vulkan 3D Roster Preview has not been tested with these replacement PNGs. Direct external-texture loading may need implementation in the editor.

## Standalone validation renders

![Red and white costumes on the supplied OBJ models](preview-1024.png)

![Face closeups with nasal strip](face-preview-1024.png)

These are standalone texture-mapping verification renders, not screenshots from the native Windows editor.
