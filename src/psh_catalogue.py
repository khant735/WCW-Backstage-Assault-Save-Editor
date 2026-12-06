"""Find named PSH files in mounted assets and group them without decoding images."""
from collections import Counter
from dataclasses import dataclass
import re


def basename(path):
    return path.replace('\\', '/').rsplit('/', 1)[-1]


def natural_key(value):
    return tuple((1, int(part)) if part.isdecimal() else (0, part.casefold())
                 for part in re.split(r'(\d+)', value))


def category(filename, path):
    """Filename-based hints, not verified game usage or wrestler mappings."""
    stem = basename(filename).casefold().removesuffix('.psh')
    archives = {part.casefold() for part in path.replace('\\', '/').split('/')[:-1]}
    if any(part.endswith('.pup') for part in archives) or basename(filename).casefold().endswith('.pup'):
        return 'Embedded PUP textures'
    if stem == 'wcwicons':
        return 'Save icons'
    if stem.startswith('l_'):
        return 'Loading screens – Lost'
    if stem.startswith('w_'):
        return 'Loading screens – Won'
    if 'wire' in stem:
        return 'Wireframes'
    if 'logo' in stem:
        return 'Logos and branding'
    if stem.startswith('he_'):
        return 'Controller and help icons'
    if stem.startswith('level'):
        return 'Arena / level textures'
    if stem.isdecimal():
        if 'fe_pinup.big' in archives:
            return 'Numbered portrait candidates'
        if 'mod3d.big' in archives:
            return 'Numbered 3D archive textures'
        return 'Other numbered textures'
    if 'loadscrn.big' in archives or stem in ('load', 'legal', 'title'):
        return 'Loading screens – General'
    if 'hud.big' in archives:
        return 'HUD and overlays'
    if 'mod3d.big' in archives:
        return 'Other 3D archive textures'
    if 'fe_pinup.big' in archives or 'portrait' in stem or 'pinup' in stem:
        return 'Portrait-related textures'
    if archives.intersection({'fe_main.big', 'fe_once.big', 'fe_sec.big', 'popup.big', 'n64vs.big'}):
        return 'Menu and interface textures'
    if 'icon' in stem:
        return 'Icons'
    return 'Other textures'


@dataclass(frozen=True)
class TextureRecord:
    filename: str
    path: str
    stored: bytes

    @property
    def category(self):
        return category(self.filename, self.path)


def group_records(records):
    groups = {}
    for record in sorted(records, key=lambda r: (natural_key(r.filename), natural_key(r.path))):
        groups.setdefault(record.category, []).append(record)
    return dict(sorted(groups.items(), key=lambda pair: natural_key(pair[0])))


def load_arena_map(path):
    """Read the bundled evidence map; keys are case-insensitive archive/member pairs."""
    import csv
    with open(path, encoding='utf-8', newline='') as source:
        return {(row['archive'].casefold(), row['filename'].casefold()): row
                for row in csv.DictReader(source)}


def arena_mapping(record, mapping):
    name = basename(record.filename).casefold()
    # Match the innermost BIG, not an unrelated containing directory.
    archives = [part.casefold() for part in record.path.replace(chr(92), '/').split('/')[:-1]
                if part.casefold().endswith('.big')]
    name = {'parkad.psh':'parkade.psh','w_parkade.psh':'w_parkad.psh',
            'l_parkade.psh':'l_parkad.psh'}.get(name, name)
    if archives:
        return mapping.get((archives[-1], name))
    # Loose files retain the exact known filename convention. PARKAD/PARKADE
    # are alternate spellings supplied by the user.
    candidates = [row for (_, member), row in mapping.items() if member == name]
    return candidates[0] if len(candidates) == 1 else None


def catalogue_groups(records, mapping):
    """Hierarchical display groups; every PSH occurrence appears exactly once."""
    groups = {}
    for record in sorted(records, key=lambda r: (natural_key(r.filename), natural_key(r.path))):
        row = arena_mapping(record, mapping)
        if record.category == 'Embedded PUP textures':
            parts = record.path.replace(chr(92), '/').split('/')
            source = next((part.upper() for part in parts if part.upper() in
                           ('CAW_PSX.BIG','CAW_DATA.BIG','COSTUMES.BIG')), 'Other PUP files')
            pup = next((part for part in reversed(parts) if part.casefold().endswith('.pup')), record.filename)
            family = re.match(r'[a-z]+', basename(pup).casefold())
            path = ('Embedded PUP textures', source, family.group() if family else 'Other filenames')
        elif row and row['arena']:
            path = ('Arena textures', 'Named arenas', row['arena'], row['kind'])
        elif row and row['level']:
            path = ('Arena textures', 'Level IDs (arena names unverified)',
                    'Level '+row['level'], row['kind'])
        elif record.category == 'Arena / level textures':
            path = ('Arena textures', 'Unclassified level textures')
        elif record.category == 'Numbered 3D archive textures':
            path = ('Numbered 3D archive textures (arena unverified)',)
        else:
            path = (record.category,)
        groups.setdefault(path, []).append(record)
    return dict(sorted(groups.items(), key=lambda pair: tuple(map(natural_key, pair[0]))))


def arena_description(record, mapping):
    row = arena_mapping(record, mapping)
    if not row:
        return ''
    if row['arena']:
        return f"{row['arena']} / {row['kind']} (filename mapping) | "
    state = f" / runtime state 0x{row['runtime_state_hex']}" if row['runtime_state_hex'] else ''
    return f"Level {row['level']} / {row['kind']}{state} (arena name unverified) | "


def embedded_pup_psh(data):
    """Return the audited complete SHPP slice, not the wrapper or palette masks."""
    import struct
    if len(data) < 0x550 or data[0] > 3 or data[0x310:0x314] != b'SHPP':
        raise ValueError('Unsupported PUP wrapper')
    w, h = struct.unpack_from('<HH', data, 0x334)
    if not w or not h or 0x350+w*h+512 != len(data):
        raise ValueError('Invalid PUP dimensions or bounds')
    if any(v not in (0, 255) for v in data[0x10:0x310]):
        raise ValueError('Invalid PUP recolour masks')
    psh = data[0x310:]
    if (len(psh_image_names(psh)) != 1 or
            struct.unpack_from('<I', psh, 20)[0] != 0x20 or
            struct.unpack_from('<I', psh, 0x20)[0] != ((16+w*h)<<8)|0x41):
        raise ValueError('Unsupported embedded PUP SHPP layout')
    return psh


def find_psh(sources, archive_entries, decompress, progress=None):
    """Scan mounted BIG/PSH/PUP roots and nested BIG directories, including RefPack.

    Named PSH files are recorded even if their image format is unsupported.
    Every occurrence has its own path; duplicate archive names are retained.
    """
    records, errors = [], []

    def walk(filename, path, data, depth):
        if filename.casefold().endswith('.psh'):
            records.append(TextureRecord(filename, path, data))
            return
        if depth >= 128:
            errors.append((path, 'Archive nesting safety limit reached'))
            return
        for _ in range(128):
            if data[:2] not in (b'\x10\xfb', b'\x11\xfb'):
                break
            data = decompress(data)
        else:
            raise ValueError('RefPack nesting safety limit reached')
        if filename.casefold().endswith('.pup'):
            records.append(TextureRecord(filename, path+'/embedded.psh', embedded_pup_psh(data)))
            return
        if data[:4] not in (b'BIGF', b'BIG4') and data[:2] != b'\xc0\xfb':
            if filename.casefold().endswith('.big'):
                errors.append((path, 'Unsupported BIG container signature'))
            return
        entries = archive_entries(data)
        counts = Counter(n for n, _, _ in entries)
        for ordinal, (child, offset, size) in enumerate(entries):
            name = basename(child)
            signature = data[offset:offset+min(size, 4)]
            if not (name.casefold().endswith(('.psh', '.big', '.pup')) or
                    signature in (b'BIGF', b'BIG4') or signature[:2] == b'\xc0\xfb'):
                continue
            # Include member ordinal for every occurrence, without altering the leaf filename.
            child_path = f'{path}/{child}'
            if counts[child] > 1:
                child_path = f'{path}/[{ordinal:06d}]/{child}'
            try:
                walk(name, child_path, data[offset:offset+size], depth+1)
            except Exception as exc:
                errors.append((child_path, str(exc)))

    roots = [(path, reader) for path, reader in sources.items()
             if basename(path).casefold().endswith(('.psh', '.big', '.pup'))]
    for i, (path, reader) in enumerate(roots):
        if progress:
            progress(i+1, len(roots), path)
        try:
            walk(basename(path), path, reader(), 0)
        except Exception as exc:
            errors.append((path, str(exc)))
    return records, errors


def unwrap_psh(data, decompress):
    for _ in range(128):
        if data[:2] not in (b'\x10\xfb', b'\x11\xfb'):
            return data
        data = decompress(data)
    raise ValueError('RefPack nesting safety limit reached')


def psh_image_names(data):
    """Read SHPP internal names in directory order without decoding pixels."""
    if data[:4] != b'SHPP':
        return ('0000',)
    if len(data) < 16:
        raise ValueError('Truncated SHPP header')
    size = int.from_bytes(data[4:8], 'little')
    count = int.from_bytes(data[8:12], 'little')
    if size != len(data) or not 1 <= count <= 4096 or 16+8*count > size:
        raise ValueError('Invalid SHPP image count or size')
    offsets = [int.from_bytes(data[20+8*i:24+8*i], 'little') for i in range(count)] + [size]
    if offsets[0] < 16+8*count or any(b-a < 16 for a,b in zip(offsets,offsets[1:])):
        raise ValueError('Invalid SHPP image offsets')
    return tuple(data[16+8*i:20+8*i].decode('ascii', errors='replace').rstrip(chr(0)) for i in range(count))


def psh_image_count(data):
    return len(psh_image_names(data))


def export_psh_pngs(data, filename, folder, decode):
    """Export each internal texture independently; never overwrite existing files."""
    from pathlib import Path
    from tempfile import mkdtemp
    from disc_index import safe_component
    names = psh_image_names(data)
    root = Path(mkdtemp(prefix=safe_component(filename)+'-', dir=folder))
    written, errors = [], []
    for i, name in enumerate(names):
        target = root / f'{i:04d}_{safe_component(name)}.png'
        created = False
        try:
            image, _ = decode(data, image_index=i)
            with target.open('xb') as out:
                created = True
                image.save(out, format='PNG')
            written.append(target)
        except Exception as exc:
            if created:
                target.unlink(missing_ok=True)
            errors.append((i, str(exc)))
    return root, written, errors
