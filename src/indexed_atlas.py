"""Pack independent user-authored indexed textures into an RGBA atlas."""
from dataclasses import dataclass
from PIL import Image


@dataclass(frozen=True)
class IndexedTexture:
    name: str
    width: int
    height: int
    indices: bytes
    palette: tuple

    def decode(self):
        if not self.name or not 1 <= self.width <= 4096 or not 1 <= self.height <= 4096:
            raise ValueError('Invalid texture name or dimensions')
        if len(self.indices) != self.width * self.height:
            raise ValueError('Index buffer size does not match dimensions')
        if not 1 <= len(self.palette) <= 256:
            raise ValueError('Palette must contain 1–256 RGBA colors')
        if any(len(c) != 4 or any(type(v) is not int or not 0 <= v <= 255 for v in c)
               for c in self.palette):
            raise ValueError('Invalid RGBA palette entry')
        if max(self.indices) >= len(self.palette):
            raise ValueError('Index outside palette')
        return Image.frombytes('RGBA', (self.width, self.height),
                               b''.join(bytes(self.palette[i]) for i in self.indices))


@dataclass(frozen=True)
class Region:
    x: int
    y: int
    width: int
    height: int


@dataclass
class IndexedAtlas:
    image: Image.Image
    regions: dict

    def uv(self, name, u, v):
        r = self.regions[name]
        if not 0 <= u < r.width or not 0 <= v < r.height:
            raise ValueError('Texel outside texture region')
        return ((r.x + u + .5) / self.image.width,
                1 - (r.y + v + .5) / self.image.height)


def build_atlas(textures, width=256, height=256):
    """Deterministic shelf packing; reject overflow instead of clipping."""
    if not 1 <= width <= 4096 or not 1 <= height <= 4096:
        raise ValueError('Invalid atlas dimensions')
    atlas = IndexedAtlas(Image.new('RGBA', (width, height)), {})
    x = y = row_height = 0
    for texture in textures:
        if texture.name in atlas.regions:
            raise ValueError('Duplicate texture name')
        w, h = texture.width, texture.height
        if w > width or h > height:
            raise ValueError('Texture exceeds atlas dimensions')
        if x + w > width:
            x, y, row_height = 0, y + row_height, 0
        if y + h > height:
            raise ValueError('Textures do not fit atlas')
        atlas.image.paste(texture.decode(), (x, y))
        atlas.regions[texture.name] = Region(x, y, w, h)
        x += w
        row_height = max(row_height, h)
    if not atlas.regions:
        raise ValueError('No textures supplied')
    return atlas


def read_indexed_png(path):
    """Load a palette PNG, preserving each source's transparency table."""
    from pathlib import Path
    path = Path(path)
    with Image.open(path) as image:
        if image.format != 'PNG' or image.mode != 'P':
            raise ValueError(f'{path.name}: expected indexed PNG')
        if not 1 <= image.width <= 4096 or not 1 <= image.height <= 4096:
            raise ValueError('Invalid texture dimensions')
        palette = image.getpalette()
        if not palette or len(palette) % 3:
            raise ValueError('Missing RGB palette')
        alpha = image.info.get('transparency')
        colors = []
        for i in range(len(palette)//3):
            a = (0 if i == alpha else 255) if isinstance(alpha, int) else (
                alpha[i] if isinstance(alpha, bytes) and i < len(alpha) else 255)
            colors.append((*palette[3*i:3*i+3], a))
        return IndexedTexture(path.name, image.width, image.height,
                              image.tobytes(), tuple(colors))


def atlas_metadata(atlas):
    from dataclasses import asdict
    return {'width': atlas.image.width, 'height': atlas.image.height,
            'uv_origin': 'bottom-left', 'texel_origin': 'top-left',
            'regions': {name: asdict(region) for name, region in atlas.regions.items()}}


def remap_obj(source, atlas):
    """Remap a user-authored OBJ whose material names equal indexed PNG filenames."""
    import math
    lines, coords, faces = [], [], []
    material = None
    for line in source.splitlines():
        fields = line.partition('#')[0].split()
        if not fields:
            continue
        tag, *args = fields
        if tag == 'vt':
            if len(args) < 2:
                raise ValueError('Invalid OBJ UV')
            coords.append(tuple(map(float, args[:2])))
        elif tag == 'usemtl':
            material = ' '.join(args)
        elif tag == 'f':
            if material not in atlas.regions or len(args) < 3:
                raise ValueError('Every face needs a material named after an input PNG')
            tokens = []
            r = atlas.regions[material]
            for token in args:
                parts = token.split('/')
                if len(parts) not in (2,3) or not parts[1]:
                    raise ValueError('Every face corner needs a UV')
                index = int(parts[1])
                i = index-1 if index > 0 else len(coords)+index
                if index == 0 or not 0 <= i < len(coords):
                    raise ValueError('Invalid OBJ UV index')
                u,v = coords[i]
                if not all(math.isfinite(t) and 0 <= t <= 1 for t in (u,v)):
                    raise ValueError('Repeating or invalid UV cannot be packed')
                a = (r.x + .5 + u*(r.width-1))/atlas.image.width
                b = 1-(r.y + .5 + (1-v)*(r.height-1))/atlas.image.height
                faces.append(f'vt {a:.17g} {b:.17g}')
                parts[1] = str(len(faces))
                tokens.append('/'.join(parts))
            lines.append('f '+' '.join(tokens))
        elif tag != 'mtllib':
            lines.append(line)
    if not faces:
        raise ValueError('No textured faces')
    # UV declarations precede all face references; other OBJ records retain order.
    return '\n'.join(['mtllib atlas.mtl', 'usemtl atlas', *faces, *lines])+'\n'
