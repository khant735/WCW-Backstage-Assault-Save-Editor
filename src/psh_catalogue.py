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
    if 'loadscrn.big' in archives or stem.startswith(('l_', 'w_')) or stem in ('load', 'legal', 'title'):
        return 'Loading screens'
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


def find_psh(sources, archive_entries, decompress, progress=None):
    """Scan mounted BIG/PSH roots and nested BIG directories, including RefPack.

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
        if data[:4] not in (b'BIGF', b'BIG4') and data[:2] != b'\xc0\xfb':
            if filename.casefold().endswith('.big'):
                errors.append((path, 'Unsupported BIG container signature'))
            return
        entries = archive_entries(data)
        counts = Counter(n for n, _, _ in entries)
        for ordinal, (child, offset, size) in enumerate(entries):
            name = basename(child)
            signature = data[offset:offset+min(size, 4)]
            if not (name.casefold().endswith(('.psh', '.big')) or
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
             if basename(path).casefold().endswith(('.psh', '.big'))]
    for i, (path, reader) in enumerate(roots):
        if progress:
            progress(i+1, len(roots), path)
        try:
            walk(basename(path), path, reader(), 0)
        except Exception as exc:
            errors.append((path, str(exc)))
    return records, errors


def psh_image_count(data):
    """Validate only the SHPP table header; individual images decode on demand."""
    if len(data) < 16 or data[:4] != b'SHPP':
        return 1
    count = int.from_bytes(data[8:12], 'little')
    if not 1 <= count <= 4096 or 16+8*count > len(data):
        raise ValueError('Invalid SHPP image count')
    return count
