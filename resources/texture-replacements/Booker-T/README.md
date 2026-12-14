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

## Face revision 2

Both costume variants now share the corrected front face tile, repeated in its original three UV slots. The previous thick moustache/goatee was replaced with a narrow moustache ending in short downward turns at the corners of the mouth; the chin and cheeks are clean-shaven. The forehead and cheek shading and chin detail were revised, while retaining the white nasal strip. A pixel comparison confirmed that every texel outside those three front-face slots and the entire alpha channel are identical to revision 1 at both resolutions. The previous version remains in Git history.

Texture artwork cannot change the silhouette of the head, cheeks, chin or hair. A truly longer hairstyle and more accurate physical head proportions would require separate user-created geometry or an appropriate alternate hair mesh. These are still experimental likeness textures, not a completed reconstruction.

Period visual reference: Booker T, May 1999, Timothy Greenfield-Sanders / Getty Images (https://www.gettyimages.co.uk/detail/news-photo/wrestler-booker-t-news-photo/541080818); 2000 promotional photo catalogued at https://pwcatalog.com/products/wcw-promo-photos-2000-wcw-booker-t-signed. The facial corrections are guided by the user's observations; no archival photograph was pasted into the texture.

## Face revision 3 — fuller moustache

Thickened and darkened the narrow moustache strip, preserving its downturned ends and the clean-shaven chin. The generated edit was packed only into a localized moustache patch in each of the three repeated front-face slots. Both costumes and both supported atlas resolutions were updated. Alpha masks and all costume texels remain unchanged. Standalone OBJ face renders at 256 and 1024 pixels were inspected; the native editor has not yet been tested.
