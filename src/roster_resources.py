"""Read-only costume resource lookup against locally supplied disc archives."""
from dataclasses import dataclass
from roster_skin import (RosterSkin, skin_selection, composite_regions,
                         partition_costume_layers, REGION_LAYOUT, member_name, face_paint_parameters)


@dataclass(frozen=True)
class Resource:
    path: str
    data: bytes


class RosterResources:
    def __init__(self, disc, entries, decompress):
        self.disc = disc
        self.entries = entries
        self.decompress = decompress
        self.cache = {}

    def decoded(self, data):
        for _ in range(32):
            if data[:2] not in (b'\x10\xfb', b'\x11\xfb'):
                return data
            data = self.decompress(data)
        raise ValueError('RefPack nesting limit')

    def archive(self, name):
        if name not in self.cache:
            matches = [n for n in self.disc.entries if n.rsplit('/', 1)[-1].casefold() == name.casefold()]
            if len(matches) != 1:
                raise ValueError(f'Missing or ambiguous archive: {name}')
            self.cache[name] = self.decoded(self.disc.read(matches[0]))
        return self.cache[name]

    def members(self, data, path):
        data = self.decoded(data)
        for ordinal, (name, offset, size) in enumerate(self.entries(data)):
            if offset < 0 or size < 0 or offset+size > len(data):
                raise ValueError('Archive member bounds')
            yield Resource(f'{path}/[{ordinal}] {name}', data[offset:offset+size]), name

    def member(self, data, path, name):
        matches = [r for r, n in self.members(data, path) if n.casefold() == name.casefold()]
        if len(matches) != 1:
            raise ValueError(f'Missing or ambiguous member: {name}')
        return matches[0]

    def costume(self, wrestler, slot):
        if not 0 <= wrestler < 64 or not 0 <= slot < 4:
            raise ValueError('Invalid roster or costume index')
        name = f'costu{wrestler*10+slot:03d}.big'
        root = self.member(self.archive('COSTUMES.BIG'), 'COSTUMES.BIG', name)
        textures = [r for r, n in self.members(root.data, root.path) if n.casefold().endswith('.pup')]
        if not textures:
            raise ValueError(f'No PUP entries in {name}')
        p = 'CAW_DATA.BIG'
        resource = Resource(p, self.archive(p))
        for member in ('cawbin.big', 'cawcobin.big', f'cawco{wrestler:03d}.bin'):
            resource = self.member(resource.data, resource.path, member)
        preset = self.decoded(resource.data)
        if len(preset) != 984:
            raise ValueError('Invalid costume preset size')
        preset = preset[slot*246:(slot+1)*246]
        return self.face_paint(textures, preset), preset

    def face_paint(self, textures, preset):
        """Resolve the shared group-5 mask omitted from stock costume BIGs."""
        selector = preset[5]
        if selector in (0, 0xff):
            return textures
        if selector > 38:
            raise ValueError(f'Invalid face paint selector {selector:02X}')
        name = f'masks{selector:03X}.pup'
        first, end = partition_costume_layers([r.path for r in textures], preset)[0]
        order = REGION_LAYOUT[0][2].split()
        rank = order.index('masks0')
        existing = [r for r in textures[first:end] if member_name(r.path).startswith('masks0')]
        if existing:
            if len(existing) != 1 or member_name(existing[0].path) != name.lower():
                raise ValueError('Costume face paint does not match preset')
            return textures
        at = next((i for i in range(first, end)
                   if order.index(member_name(textures[i].path)[:6]) > rank), end)
        mask = self.member(self.archive('CAW_PSX.BIG'), 'CAW_PSX.BIG', name)
        return textures[:at] + [mask] + textures[at:]

    def skin(self, preset):
        bank, palette_name = skin_selection(preset)
        root = 'CAW_DATA.BIG'
        data = self.archive(root)
        palette_archive = self.member(data, root, 'skinpals.big')
        palette = self.decoded(self.member(palette_archive.data, palette_archive.path, palette_name).data)
        skin_archive = self.member(data, root, f'skint_{bank:02d}.big')
        layers = [self.member(skin_archive.data, skin_archive.path, f'skint{i}{bank:02d}.pup')
                  for i in range(8)]
        return RosterSkin(palette, layers, self.decoded, preset), palette_name

    def costume_regions(self, textures, preset, skin):
        """Build read-only derived regions; profile hashes cover all dependencies."""
        from hashlib import sha256
        regions = []
        images = {}
        associations = {}
        preview_regions = {}
        original = next((r for r in textures if not r.path.startswith('CAW_PSX.BIG/')), textures[0])
        root = original.path.rsplit('/', 1)[0]
        for name, base, members, image in composite_regions(skin, textures, preset):
            digest = sha256(b'roster-region-v1' + preset + skin.palette)
            if (name == 'Head' and any(any(p) for p in face_paint_parameters(preset))
                    and any(member_name(r.path).startswith('masks0') for r in members)):
                digest.update(b'native-face-paint-recolour-v1')
            if any(r.path in skin.recoloured_layers and not member_name(r.path).startswith('masks0')
                   for r in members):
                digest.update(b'native-costume-recolour-v1')
            dependencies = ([] if base is None else [skin.layers[base]]) + list(members)
            for source in dependencies:
                digest.update(source.path.encode('utf-8') + b'\0')
                digest.update(sha256(source.data).digest())
            path = f'{root}/Composited region - {name}'
            regions.append(Resource(path, digest.digest()))
            images[path] = image
            preview_regions[path] = name
            for source in members:
                associations[source.path] = image
                preview_regions[source.path] = name
        skin.region_images = images
        skin.layer_regions = associations
        skin.preview_regions = preview_regions
        return regions

    def geometry(self):
        return [r for r,n in self.members(self.archive('MOD3D.BIG'), 'MOD3D.BIG')
                if n.casefold().endswith('.v3o')]
