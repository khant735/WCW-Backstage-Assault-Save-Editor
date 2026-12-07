"""Roster-only reconstruction of the native skin base and transparent PUP layers."""
import re
import struct
from PIL import Image

# Skin base associations from native 25-byte layer descriptors at 8010FAC0.
# Ambiguous families are resolved by matching the original texture dimensions.
SKIN_PARTS = (
    'heads0 face_1 tatne0 faceh0 earri0 neckl2 neck20 masks0 pants0 ripma0 hair_1 blood0 headb0 glass0 bangs0',
    'abs__0 tatch0 tshir0 lgoch0 ripsh0 neckl0 neckt0 jacke0',
    'abs__1 tatba0 tshir1 lgoch0 ripsh1 neckl1 neckt1 jacke1',
    'tatar0 armmi0 armmi1 tshir2 ripsh2 armba0 elbwp0 glove0 jacke2',
    'tatar1 armmi2 armmi3 tshir3 ripsh3 armba1 elbwp1 glove1 jacke3',
    'tatle0 pants0 pantp0 rippa0 rippa1 boots1 kneep0 belts0 tshir4 jacke4',
    'tatle1 pants1 pantp1 lgobu0 boots2 kneep1 belts1 tshir5 jacke5',
    'boots0 pants2 kneep2',
)


def skin_selection(preset):
    """Native group 0 selects body bank; group 1 is the hexadecimal PAL ID."""
    if len(preset) != 246 or preset[0] > 7:
        raise ValueError('Invalid costume skin/body selectors')
    bank = 1 if preset[0] < 6 else 2
    selector = preset[1]
    if selector not in (1, 2, 3, 4, 5, 6, 7, 10, 11, 12, 13, 14):
        raise ValueError(f'No native skin palette for selector {selector:02X}')
    return bank, f'SKINT1{selector:02X}.pal'


def pup_pixels(raw):
    """Extract the original 8-bit PUP plane and 256 BGR555 entries."""
    if len(raw) < 0x550 or raw[0x310:0x314] != b'SHPP' or raw[0] > 3:
        raise ValueError('Invalid skin PUP wrapper')
    header, w, h = struct.unpack_from('<IHH', raw, 0x330)
    end = 0x340 + w*h
    if (not w or not h or header != (((w*h+16)<<8)|0x41)
            or end+528 != len(raw) or raw[end] != 0x23):
        raise ValueError('Invalid indexed PUP bounds')
    return (w,h), raw[0x340:end], raw[end+16:]


def render_pup(raw, palette=None, overlay=False):
    size, indices, embedded = pup_pixels(raw)
    external_palette = palette is not None
    if palette is None:
        palette = embedded
    if len(palette) != 512:
        raise ValueError('Invalid native skin palette size')
    if not overlay and external_palette and max(indices) >= 32:
        raise ValueError('Skin indices outside native 32-colour range')
    colors = []
    for (word,) in struct.iter_unpack('<H', palette):
        transparent = word in (0x03e0, 0x83e0) if overlay else word == 0
        # The native preparation promotes near-black colours to 0x0421;
        # index zero is reserved for the green sentinel, not black clothing.
        if (overlay or external_palette) and (word & 0x7fff) in (0,1,32,33,1024,1025,1056,1057):
            word = 0x0421
            transparent = False
        rgb = tuple(((word >> s) & 31)*255//31 for s in (0,5,10))
        colors.append(bytes((*rgb, 0 if transparent else 255)))
    return Image.frombytes('RGBA', size, b''.join(colors[i] for i in indices))


class RosterSkin:
    """One costume-scoped palette context; no cache shared across costumes."""
    def __init__(self, palette, layers, decoded):
        self.palette = palette
        self.layers = layers
        self.decoded = decoded
        self.base_images = [render_pup(decoded(r.data), palette) for r in layers]
        self.base_by_path = {r.path: im for r, im in zip(layers, self.base_images)}
        self.region_images = {}
        self.layer_regions = {}

    def image(self, record):
        if record.path in self.region_images:
            return self.region_images[record.path].copy()
        if record.path in self.layer_regions:
            return self.layer_regions[record.path].copy()
        return self.layer_image(record)

    def layer_image(self, record):
        if record.path in self.base_by_path:
            return self.base_by_path[record.path].copy()
        raw = self.decoded(record.data)
        size, _, _ = pup_pixels(raw)
        name = record.path.rsplit(' ', 1)[-1].rsplit('/', 1)[-1].lower()
        family = name[:6]
        if not re.fullmatch(r'[a-z_]{5}[0-9][0-9a-f]{2}\.pup', name):
            return render_pup(raw)
        candidates = [im for i, im in enumerate(self.base_images)
                      if family in SKIN_PARTS[i].split() and im.size == size]
        if len(candidates) != 1:
            return render_pup(raw)
        # Native green sentinel is transparent; clothing and facial overlay
        # colours retain their original palette, not the skin palette.
        return Image.alpha_composite(candidates[0], render_pup(raw, overlay=True))


# The native layer descriptor table has two head variants (same archive
# layer order); the stock costume archive stores one. Arms have distinct
# entries even when the texture filenames happen to be identical.
REGION_LAYOUT = (
    ('Head', 0, 'heads0 face_1 tatne0 faceh0 earri0 neckl2 masks0 pants0 ripma0 hair_1 blood0 headb0 glass0 bangs0'),
    ('Hair', None, 'hair_0'),
    ('Torso front', 1, SKIN_PARTS[1]),
    ('Torso back', 2, SKIN_PARTS[2]),
    ('Arm 1', 3, 'tatar0 armmi0 tshir2 ripsh2 armba0 elbwp0 glove0 jacke2'),
    ('Arm 2', 3, 'tatar0 armmi1 tshir2 ripsh2 armba0 elbwp0 glove0 jacke2'),
    ('Arm 3', 4, 'tatar1 armmi2 tshir3 ripsh3 armba1 elbwp1 glove1 jacke3'),
    ('Arm 4', 4, 'tatar1 armmi3 tshir3 ripsh3 armba1 elbwp1 glove1 jacke3'),
    ('Legs front', 5, 'tatle0 tatle0 pants0 pantp0 rippa0 rippa1 boots1 kneep0 kneep0 belts0 tshir4 jacke4'),
    ('Legs back', 6, 'tatle1 tatle1 pants1 pantp1 lgobu0 boots2 kneep1 kneep1 belts1 tshir5 jacke5'),
    ('Feet', 7, 'boots0 pants2 kneep2 kneep2'),
)


def member_name(path):
    return path.rsplit('/', 1)[-1].split('] ', 1)[-1].lower()


def partition_costume_layers(paths, preset):
    """Resolve ordered archive occurrences against native region descriptors.

    The archive omits inactive layers. Match an ordered subsequence per region,
    not a dictionary of filenames (left/right overlays can repeat). In the
    four ambiguous stock archives, the left/right arm tattoo selectors
    resolve the boundary. Never silently select an ambiguous partition.
    """
    from functools import lru_cache
    if len(preset) != 246 or len(paths) > 256:
        raise ValueError('Invalid costume layer inventory')
    names = [member_name(path) for path in paths]
    if any(not re.fullmatch(r'[a-z_]{5}[0-9][0-9a-f]{2}\.pup', n) for n in names):
        raise ValueError('Unexpected costume PUP name')

    @lru_cache(None)
    def solve(region, first):
        if region == len(REGION_LAYOUT):
            return [()] if first == len(names) else []
        order = REGION_LAYOUT[region][2].split()
        options = []
        cursor = 0
        for end in range(first, len(names)+1):
            if end > first:
                name = names[end-1]
                family = name[:6]
                if family.startswith('tatar') and region in (4,5,6,7):
                    if int(name[6:8],16) != preset[26+region%2]:
                        break
                try:
                    cursor = order.index(family, cursor)+1
                except ValueError:
                    break
            for tail in solve(region+1,end):
                options.append(((first,end),)+tail)
                if len(options) == 2:
                    return options
        return options

    matches = solve(0,0)
    if len(matches) != 1:
        raise ValueError('Costume layer order is missing or ambiguous; use individual PUP diagnostics')
    return matches[0]


def composite_regions(skin, textures, preset):
    """Compose normal layers over the correct native skin base in archive order.

    This reconstructs the visible layer stack, not the full GPU CLUT allocation,
    special cutout operations or costume-specific masked recolouring.
    """
    spans = partition_costume_layers([r.path for r in textures], preset)
    for (name, base, _), (first,end) in zip(REGION_LAYOUT, spans):
        members = textures[first:end]
        if base is None and not members:
            continue
        image = skin.base_images[base].copy() if base is not None else None
        for record in members:
            overlay = render_pup(skin.decoded(record.data), overlay=True)
            if image is None:
                image = overlay
            elif image.size != overlay.size:
                raise ValueError(f'Layer dimensions do not match {name}: {record.path}')
            else:
                image = Image.alpha_composite(image, overlay)
        yield name, base, members, image
