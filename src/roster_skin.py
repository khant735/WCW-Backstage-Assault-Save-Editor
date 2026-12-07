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


# Preset import uses these serialized default markers to request the original
# palette (zero native colour tuple).
DEFAULT_COLOUR_MARKERS = (b'\x94\x10\x10\x00', b'\x29\x52\xd6\x80', b'\x05\x17\x04\x00')


# Serialized group parameter offsets/counts from group_mapping.csv. Native
# colour group IDs use a different order (selector_destination - 0x171).
COLOUR_GROUPS = {
    2: (0x2c, 2), 3: (0x34, 1), 4: (0x38, 2), 5: (0x40, 3),
    6: (0x4c, 2), 7: (0x54, 1), 9: (0x58, 2), 10: (0x60, 2),
    11: (0x68, 1), 12: (0x6c, 2), 13: (0x74, 2), 14: (0x7c, 3),
    15: (0x88, 2), 16: (0x90, 2), 18: (0x98, 1),
    22: (0x9c, 3), 23: (0xa8, 1), 24: (0xac, 1), 25: (0xb0, 2),
    26: (0xb8, 1), 27: (0xbc, 1), 28: (0xc0, 3), 29: (0xcc, 2),
    30: (0xd4, 2), 34: (0xdc, 1), 35: (0xe0, 1),
    36: (0xe4, 1), 37: (0xe8, 1), 38: (0xec, 2),
}

# Each family uses the original source palette count (descriptor byte 2),
# not the 256 entries in the PUP table. The count differs for short/long
# shirt and jacket sections. See 8010FAC0 and 8010FAF0 in Big Sexy RAM.
FAMILY_COLOURS = {
    'face_1': (2, 12), 'hair_0': (3, 20), 'hair_1': (3, 20),
    'headb0': (4, 15), 'masks0': (5, 25), 'tatne0': (6, 2),
    'glass0': (7, 10), 'tatba0': (9, 8), 'tatch0': (10, 8),
    'faceh0': (11, 10), 'earri0': (12, 5),
    **{f'tshir{i}': (13, 32 if i < 4 else 25) for i in range(6)},
    **{f'jacke{i}': (14, 32 if i < 4 else 25) for i in range(6)},
    **{f'neckl{i}': (15, 10) for i in range(3)},
    'neck20': (15, 10), 'neckt0': (16, 10), 'neckt1': (16, 10),
    'glove0': (22, 22), 'glove1': (22, 22),
    **{f'armmi{i}': (23, 22) for i in range(4)},
    'elbwp0': (24, 15), 'elbwp1': (24, 15),
    'armba0': (25, 22), 'armba1': (25, 22),
    **{f'pants{i}': (28, 25) for i in range(3)},
    'belts0': (29, 15), 'belts1': (29, 15),
    'pantp0': (30, 25), 'pantp1': (30, 25),
    **{f'boots{i}': (38, 25) for i in range(3)},
}


def colour_parameters(preset, group):
    start, count = COLOUR_GROUPS[group]
    if preset is None:
        return (bytes(4),) * count
    if len(preset) != 246:
        raise ValueError('Invalid costume preset size')
    return tuple(bytes(4) if p in DEFAULT_COLOUR_MARKERS else p
                 for p in (preset[i:i+4] for i in range(start, start+4*count, 4)))


def face_paint_parameters(preset):
    return colour_parameters(preset, 5)


def native_brightness(channel, setting):
    """FLUFF 800EC6C8 / 800EC6F0: integer contrast/brightness curve."""
    if setting < 128:
        return (channel * (setting + (setting * (128-setting) >> 8))) >> 7
    if setting == 128:
        return channel
    delta = setting - 128
    setting -= (delta * (128-delta)) >> 8
    return min(255, (channel * (255-setting) + (setting-128)*255) >> 7)


def inverse_brightness():
    """Recreate the 256-entry inverse curve built at 800ECFEC–800ED1DC."""
    curve = [native_brightness(128, i) for i in range(256)]
    result = []
    for value in range(256):
        if value == 128:
            result.append(128)
            continue
        lo, hi = (0, 128) if value < 128 else (128, 256)
        j = next((j for j in range(lo, hi) if curve[j] > value), hi)
        if j == hi:
            selected = 128 if value < 128 else 255
        elif value < 128:
            selected = j-1 if value-curve[j-1] < curve[j]-value else j
        else:
            selected = j if curve[j]-value < value-curve[j-1] else j-1
        result.append(selected)
    return bytes(result)


INVERSE_BRIGHTNESS = inverse_brightness()


def native_luminance(word):
    r, g, b = (((word >> shift) & 31) << 3 for shift in (0, 5, 10))
    return (29*r + 60*g + 11*b) // 100


def masked_palette(raw, parameters, source_count):
    """Apply native mask-group palette operations to a PUP layer.

    800EC100 remaps
    palette indices and their masks before 800ECC5C, excluding green
    transparency and promoting near-black. Work in the original index
    space, but reproduce the same per-mask source average and output.
    """
    _, _, embedded = pup_pixels(raw)
    if not 0 < source_count <= 256:
        raise ValueError('Invalid native source palette count')
    if not any(any(param) for param in parameters[:raw[0]]):
        return None
    words = list(struct.unpack('<256H', embedded))
    for i, word in enumerate(words):
        if (word & 0x7fff) in (0, 1, 32, 33, 1024, 1025, 1056, 1057):
            words[i] = 0x0421
    source = words.copy()
    for slot, param in enumerate(parameters[:raw[0]]):
        mask = raw[0x10+slot*256:0x110+slot*256]
        selected = [i for i in range(source_count) if mask[i] and source[i] not in (0x03e0, 0x83e0)]
        if not selected:
            continue
        if not any(param):
            for i in selected:
                words[i] = source[i]
            continue
        average = sum(native_luminance(source[i]) for i in selected)//len(selected)
        delta = 128 - INVERSE_BRIGHTNESS[average]
        for i in selected:
            # 800ECB00 offsets the source luminance by the signed delta,
            # scales the requested RGB by that luminance, then 800EC748
            # applies the fourth byte before quantising to BGR555.
            luminance = native_luminance(source[i]) + delta
            if not 0 <= luminance <= 255:  # unsigned native clamp
                luminance = 255
            channels = [native_brightness(c*luminance//255, param[3]) for c in param[:3]]
            word = sum((channel >> 3) << shift for channel, shift in zip(channels, (0, 5, 10)))
            words[i] = word or 0x0421
    return struct.pack('<256H', *words)


def face_paint_palette(raw, preset):
    return masked_palette(raw, face_paint_parameters(preset), 25)


def render_pup(raw, palette=None, overlay=False, recoloured=False):
    size, indices, embedded = pup_pixels(raw)
    external_palette = palette is not None
    if palette is None:
        palette = embedded
    if len(palette) != 512:
        raise ValueError('Invalid native skin palette size')
    if not overlay and external_palette and max(indices) >= 32:
        raise ValueError('Skin indices outside native 32-colour range')
    colors = []
    for i, (word,) in enumerate(struct.iter_unpack('<H', palette)):
        alpha_word = struct.unpack_from('<H', embedded, i*2)[0] if recoloured else word
        transparent = alpha_word in (0x03e0, 0x83e0) if overlay else word == 0
        # The native preparation promotes near-black colours to 0x0421;
        # index zero is reserved for the green sentinel, not black clothing.
        if not recoloured and (overlay or external_palette) and (word & 0x7fff) in (0,1,32,33,1024,1025,1056,1057):
            word = 0x0421
            transparent = False
        rgb = tuple(((word >> s) & 31)*255//31 for s in (0,5,10))
        colors.append(bytes((*rgb, 0 if transparent else 255)))
    return Image.frombytes('RGBA', size, b''.join(colors[i] for i in indices))


class RosterSkin:
    """One costume-scoped palette context; no cache shared across costumes."""
    def __init__(self, palette, layers, decoded, preset=None):
        self.palette = palette
        self.layers = layers
        self.decoded = decoded
        self.preset = preset
        self.base_images = [render_pup(decoded(r.data), palette) for r in layers]
        self.base_by_path = {r.path: im for r, im in zip(layers, self.base_images)}
        self.region_images = {}
        self.layer_regions = {}
        self.preview_regions = {}
        self.layer_colour_specs = {}
        self.recoloured_layers = set()

    def image(self, record):
        if record.path in self.region_images:
            return self.region_images[record.path].copy()
        if record.path in self.layer_regions:
            return self.layer_regions[record.path].copy()
        return self.layer_image(record)

    def preview_mirrored(self, record):
        """Use reading orientation for the reported mirrored rear-leg lettering.

        Only the standalone human-facing preview is reoriented. Keep native
        pixels for the manual atlas and its UVs, and allow a raw view in the UI.
        """
        region = self.preview_regions.get(record.path)
        if region is not None:
            return region == 'Legs back'
        if record.path == self.layers[6].path:
            return True
        # Fallback for a failed region partition: these families belong only
        # to the rear-leg region, even without the occurrence association.
        family = member_name(record.path)[:6]
        return family in SKIN_PARTS[6].split()

    def preview_image(self, record, individual=False, mirrored=None):
        image = self.layer_image(record) if individual else self.image(record)
        if mirrored is None:
            mirrored = self.preview_mirrored(record)
        return image.transpose(Image.Transpose.FLIP_LEFT_RIGHT) if mirrored else image

    def overlay_image(self, record, preset=None):
        raw = self.decoded(record.data)
        self.recoloured_layers.discard(record.path)
        family = member_name(record.path)[:6]
        spec = self.layer_colour_specs.get(record.path, FAMILY_COLOURS.get(family))
        if spec is not None:
            group, count = spec
            adjusted = masked_palette(raw, colour_parameters(self.preset if preset is None else preset, group), count)
            if adjusted is not None:
                self.recoloured_layers.add(record.path)
                return render_pup(raw, adjusted, overlay=True, recoloured=True)
        return render_pup(raw, overlay=True)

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
        overlay = self.overlay_image(record)
        if len(candidates) != 1:
            # A recoloured layer may have no unique skin base (e.g. hair).
            # Show its own transparent texture without inventing a base.
            return overlay if record.path in self.recoloured_layers else render_pup(raw)
        # Native green sentinel is transparent; the mapped costume layers
        # use their own preset palette parameters, not the skin palette.
        return Image.alpha_composite(candidates[0], overlay)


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


def region_colour_specs(region, paths, preset):
    """Resolve per-occurrence groups for shared left/right layer families."""
    families = [member_name(path)[:6] for path in paths]
    specs = [FAMILY_COLOURS.get(family) for family in families]
    for i, family in enumerate(families):
        if family == 'lgoch0' and region == 'Torso front':
            specs[i] = (18, 16)  # back logo has no colour tuple
        elif family.startswith('tatar') and region.startswith('Arm '):
            specs[i] = (26 + (int(region[-1])-1) % 2, 5)
    for prefix, groups, count in (('tatle', (34, 35), 3), ('kneep', (36, 37), 7)):
        positions = [i for i, family in enumerate(families) if family.startswith(prefix)]
        if not positions:
            continue
        if len(positions) == 2:
            # Native left then right descriptors reserve separate ranges.
            for i, group in zip(positions, groups):
                specs[i] = (group, count)
        elif len(positions) == 1:
            i = positions[0]
            selector = int(member_name(paths[i])[6:8], 16)
            candidates = [group for group in groups if preset[group] == selector]
            if len(candidates) == 1 or (len(candidates) == 2
                    and colour_parameters(preset, candidates[0]) == colour_parameters(preset, candidates[1])):
                specs[i] = (candidates[0], count)
            # If a single layer could belong to either side with conflicting
            # colour tuples, leave it unchanged rather than invent a side.
    return specs


def composite_regions(skin, textures, preset):
    """Compose normal layers over the correct native skin base in archive order.

    This reconstructs the visible layer stack, not the full GPU CLUT allocation,
    special cutout operations or cross-layer shared CLUT interactions.
    """
    spans = partition_costume_layers([r.path for r in textures], preset)
    skin.preset = preset
    skin.layer_colour_specs = {}
    skin.recoloured_layers = set()
    for (name, base, _), (first,end) in zip(REGION_LAYOUT, spans):
        members = textures[first:end]
        skin.layer_colour_specs.update(zip((r.path for r in members),
            region_colour_specs(name, [r.path for r in members], preset)))
        if base is None and not members:
            continue
        image = skin.base_images[base].copy() if base is not None else None
        for record in members:
            overlay = skin.overlay_image(record, preset)
            if image is None:
                image = overlay
            elif image.size != overlay.size:
                raise ValueError(f'Layer dimensions do not match {name}: {record.path}')
            else:
                image = Image.alpha_composite(image, overlay)
        yield name, base, members, image
