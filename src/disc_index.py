"""Reference map validation and byte-preserving archive export."""
import csv
import hashlib
import io
import re
from pathlib import Path


class DiscIndex:
    def __init__(self, path):
        self.roots = {}
        self.members = {}
        self.records = []
        sections = re.split(r'^===== (.+?) =====\s*$', Path(path).read_text(encoding='utf-8'), flags=re.M)
        for section, body in zip(sections[1::2], sections[2::2]):
            for row in csv.DictReader(io.StringIO(body.strip())):
                if section == 'disc_root.csv':
                    self.roots[row['path']] = row
                elif '.records' in section:
                    self.records.append(row)
                else:
                    key = (row['root'], row['ordinal_path'])
                    if key in self.members:
                        raise ValueError('Duplicate ordinal: '+str(key))
                    self.members[key] = row
        if not self.roots:
            raise ValueError('Missing reference roots')

    def verified(self, disc, big_entries, include_records=False):
        """Yield verified root data and members; never trust mismatching offsets."""
        for name, row in self.roots.items():
            if disc.entries.get(name) != (int(row['lba']), int(row['size_bytes'])):
                raise ValueError('ISO extent mismatch: '+name)
            data = disc.read(name)
            if hashlib.sha256(data).hexdigest() != row['sha256']:
                raise ValueError('Reference hash mismatch: '+name)
            yield name, data
            cache = {'': data}
            directories = {}
            for (root, ordinal), member in self.members.items():
                if root != name:
                    continue
                parent, _, index = ordinal.rpartition('/')
                container = cache[parent]
                if parent not in directories:
                    directories[parent] = big_entries(container, occurrences=True)
                entry = directories[parent][int(index)]
                offset, size = int(member['offset_relative_to_parent']), int(member['size_bytes'])
                if entry[1:] != (offset, size):
                    raise ValueError('Member extent mismatch: '+member['path'])
                payload = container[offset:offset+size]
                if payload[:len(member['magic_hex'])//2].hex() != member['magic_hex']:
                    raise ValueError('Member magic mismatch: '+member['path'])
                if member['kind'] == 'BIGF container' or include_records:
                    cache[ordinal] = payload
                yield f'{member["path"]} [{ordinal}]', payload
            if include_records:
                for record in self.records:
                    if record['root'] != name:
                        continue
                    parent = cache[record['parent_ordinal_path']]
                    offset, size = int(record['offset_relative_to_parent']), int(record['size_bytes'])
                    if offset < 0 or size < 0 or offset+size > len(parent):
                        raise ValueError('Internal record outside parent: '+record['parent_path'])
                    label = f'{record["parent_path"]} [{record["parent_ordinal_path"]}]/record_{record["record_kind"]}_{record["record_ordinal"]}_{record["name_or_id"]}.bin'
                    yield label, parent[offset:offset+size]


def safe_component(name):
    # Windows reserved names, separators and trailing dots cannot escape the output.
    clean = re.sub(r'[^A-Za-z0-9_.-]', '_', name).strip('. ')[:100] or 'unnamed'
    if clean.split('.')[0].upper() in {'CON','PRN','AUX','NUL',*(f'COM{i}' for i in range(1,10)),*(f'LPT{i}' for i in range(1,10))}:
        clean = '_'+clean
    return clean


def export_raw(data, target, children, recursive=False, depth=0):
    """Keep every stored container and member, including duplicate names."""
    if depth > 64:
        raise ValueError('Archive nesting limit')
    with target.open('xb') as f:
        f.write(data)
    count = 1
    if recursive:
        entries = children(data)
        if entries:
            folder = target.with_name(target.name+'.members')
            folder.mkdir()
            for i, (name, offset, size) in enumerate(entries):
                if offset < 0 or size < 0 or offset+size > len(data):
                    raise ValueError('Invalid child extent')
                count += export_raw(data[offset:offset+size], folder / f'{i:06d}_{safe_component(name)}', children, True, depth+1)
    return count


def original_component(name):
    """Preserve legal Windows filenames, including spaces and case."""
    clean = re.sub(r'[<>:"/\\|?*\x00-\x1f]', '_', name).rstrip(' .') or 'unnamed'
    if clean.split('.')[0].upper() in {'CON','PRN','AUX','NUL',*(f'COM{i}' for i in range(1,10)),*(f'LPT{i}' for i in range(1,10))}:
        clean = '_'+clean
    return clean


def export_game_structure(disc, destination, children, decode_container=None):
    """Export a complete disc, replacing recognized containers with folders.

    Stored containers are retained separately; the manifest records every
    output, original name, ordinal, parent offset, LBA and hash.
    """
    import json
    root = Path(destination)
    root.mkdir()  # must be a new directory
    archives = root/'_original_archives'
    archives.mkdir()
    errors = []
    counts = dict(files=0, containers=0, roots=0)
    used = {}

    def unique(directory, name):
        names = used.setdefault(directory, set())
        filename = original_component(name)
        candidate = filename
        stem, suffix = Path(filename).stem, Path(filename).suffix
        i = 1
        while candidate.casefold() in names or (directory/candidate).exists():
            candidate = f'{stem}__{i}{suffix}'
            i += 1
        names.add(candidate.casefold())
        return directory/candidate

    with (root/'extraction_manifest.jsonl').open('x', encoding='utf-8') as manifest:
        def row(**fields):
            manifest.write(json.dumps(fields, ensure_ascii=True)+'\n')

        def walk(data, target, chain, lba, offset=None, depth=0):
            info = dict(chain=chain, lba=lba, offset_relative_to_parent=offset,
                        size=len(data), sha256=hashlib.sha256(data).hexdigest())
            entries = None
            payload = data
            try:
                if depth >= 64:
                    raise ValueError('Archive nesting limit')
                entries = children(payload)
                if entries is None and decode_container is not None:
                    decoded = decode_container(payload)
                    if decoded is not None:
                        candidate = children(decoded)
                        if candidate:
                            entries, payload = candidate, decoded
                if entries and any(o<0 or z<0 or o+z>len(payload) for _,o,z in entries):
                    raise ValueError('Invalid child extent')
            except Exception as exc:
                errors.append(f'{target.relative_to(root)}: {exc}')
                entries = None
            if not entries:
                with target.open('xb') as f:
                    f.write(data)
                counts['files'] += 1
                row(**info, kind='file', output=str(target.relative_to(root)))
                return
            target.mkdir()
            stored = archives/target.relative_to(root)
            stored = stored.with_name(stored.name+'.stored')
            stored.parent.mkdir(parents=True, exist_ok=True)
            with stored.open('xb') as f:
                f.write(data)
            counts['containers'] += 1
            row(**info, kind='container', output=str(target.relative_to(root)),
                stored=str(stored.relative_to(root)), decoded_children=payload is not data)
            for i,(name,o,z) in enumerate(entries):
                child = unique(target, name or f'entry_{i:04d}')
                walk(payload[o:o+z], child, chain+[dict(name=name,index=i)], lba,o,depth+1)

        # Reserve the metadata names before assigning disc paths.
        used[root] = {'_original_archives','extraction_manifest.jsonl','extraction_errors.txt'}
        folders = {'': root}
        for name,(lba,size) in disc.entries.items():
            try:
                parts = name.split('/')
                prefix = ''
                parent = root
                for part in parts[:-1]:
                    previous = prefix
                    prefix = (prefix+'/'+part).lstrip('/')
                    if prefix not in folders:
                        folders[prefix] = unique(folders[previous],part)
                        folders[prefix].mkdir()
                    parent = folders[prefix]
                walk(disc.read(name),unique(parent,parts[-1]),[dict(name=name)],lba)
                counts['roots'] += 1
            except Exception as exc:
                errors.append(f'{name}: {exc}')
    if errors:
        (root/'extraction_errors.txt').write_text('\n'.join(errors),encoding='utf-8')
    return counts, errors
