"""Build the USA SLUS-01274 unlock reference from extracted disc files."""
import argparse
import csv
import hashlib
import sqlite3
import struct
from collections import defaultdict
from pathlib import Path

RES = Path(__file__).resolve().parents[1] / "resources"
BASE = 0x800B1B20


def checked(path, digest):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"Unexpected revision of {path.name}")
    return data


def read_string(data, start):
    return data[start:data.index(b'\0', start)].decode('latin1').replace('\n', ' ').strip()


def bit(base, index):
    return f'0x{base + index // 8:03X}', f'0x{1 << (index % 8):02X}'


def build(folder):
    f = checked(folder/'FLUFF.OVR', 'cd6406052aab017f1d5ee3b3b980809d8c2a56f71f5e39b095cd22a4c2d434fd')
    game = checked(folder/'GAME.OVR', '7b934b6e2f7b92691879c7f46e6a8b5ef1f3633ca871c28b35ace0820a243d25')
    data = checked(folder/'DATA.BIG', '2b56d4d541e7c72e6847b0aecd3ea7e8b4f5fd105f685414f7b90958fb2a15a4')
    presets = checked(RES/'costume_presets.bin', '6dee15065a4d25d8d895112941685a8391c4ef9509139ab83ca883acf319667e')
    pos = data.index(b'wrestler.pch\0', 16, struct.unpack_from('>I', data, 12)[0])
    off, size = struct.unpack_from('>II', data, pos-8)
    pch = data[off:off+size]

    def label(addr):
        return read_string(f, struct.unpack_from('<I', f, addr-BASE)[0]-BASE)

    tables = {}
    # The move-name loader walks 28-byte records. Keep the original animation code.
    move_ids = struct.unpack_from('<16H', f, 0x8010EB30-BASE)
    if move_ids[11:] != (0,)*5 or len(set(move_ids[:11])) != 11:
        raise ValueError("Move lock layout")
    moves = tables['moves'] = []
    count = struct.unpack_from('<I', pch, 0x9650)[0]
    pool = 0x9654 + count*28 + 4
    for i in range(count):
        a, b = struct.unpack_from('<II', pch, 0x9654+28*i)
        name, code = read_string(pch, pool+a), read_string(pch, pool+b)
        lock = move_ids.index(i) if i in move_ids[:11] else None
        offset, mask = bit(0x290, lock) if lock is not None else (None, None)
        moves.append(dict(move_id=i, name=name, animation=code, lock_index=lock,
                          save_offset=offset, mask=mask,
                          status='Move lock table' if lock is not None else 'Outside move lock table'))
    tables['move_locks'] = sorted((r for r in moves if r['mask']), key=lambda r:r['lock_index'])

    arenas = tables['arenas'] = []
    for i in range(7):
        masks = [f[0x800B91C4-BASE+i+7*k] for k in range(3)]
        arenas.append(dict(arena_id=i, name=label(0x800B9238+4*i), resource=label(0x800B6310+4*i),
                           save_offset='0x292', mask=bit(0x292,i)[1], alternate_offset='0x42B',
                           progress_offset='0x3BA', reward_masks=' / '.join(f'0x{x:02X}' for x in masks),
                           condition='Initially available' if i==0 else 'Win here (in-game hint)'))
    doors = tables['doors'] = []
    for i in range(31):
        obj = struct.unpack_from('<H',game,0x800E9F80-BASE+2*i)[0]
        link = struct.unpack_from('<H',game,0x800E9FC0-BASE+2*i)[0]
        dest = struct.unpack_from('<b',game,0x800EA118-BASE+i)[0]
        target = {4:5, 5:4}.get(dest,dest) if obj and dest>=0 else None
        doors.append(dict(row_id=i, object_id=obj, linked_id=link, destination_raw=dest,
                          arena_id=target, destination=arenas[target]['name'] if target is not None else None,
                          runtime_address='0x80095E3C' if target is not None else None,
                          runtime_mask=bit(0,target)[1] if target is not None else None,
                          status='Zero ID, unclassified' if not obj else
                          'No arena destination' if dest<0 else 'Destination gate, set blocks transition'))

    locks = set()
    for p in range(0x8010EB04-BASE,0x8010EB30-BASE,2):
        if f[p:p+2]==b'\xff\xff':
            break
        locks.add(tuple(f[p:p+2]))
    costumes = tables['costumes'] = []
    usage = defaultdict(list)
    for row in range(64):
        record = 12+508*row
        name = read_string(pch, 0x7f10+struct.unpack_from('<I',pch,record+4)[0])
        ident = pch[record+0x1f6]
        for slot in range(4):
            title = label(0x80104410+16*ident+4*slot)
            off, mask = bit(0x288,ident) if (ident,slot) in locks else (None,None)
            costumes.append(dict(roster_index=row, wrestler=name, internal_id=ident, slot=slot,
                                 costume=title, archive=f'costu{10*row+slot:03}.big', save_offset=off, mask=mask))
            start = 984*row+246*slot
            for g, choice in enumerate(presets[start:start+40]):
                if g not in (0,21,31) and choice!=255:
                    usage[g,choice].append((row,slot,name,title))
    tables['costume_locks'] = [r for r in costumes if r['mask']]
    parts = tables['parts'] = []
    owners = tables['preset_links'] = []
    with (RES/'menu_choices.csv').open(encoding='utf-8-sig',newline='') as source:
        for r in csv.DictReader(source):
            g, choice = int(r['candidate_group']), int(r['menu_index'])
            addr = int(r['pointer_address'],16)
            if label(addr)!=r['text'].strip():
                raise ValueError(f'Menu mismatch at {addr:X}')
            users = usage[g,choice]
            parts.append(dict(group_id=g, category=r['label'], menu_index=choice, part=r['text'],
                              pointer=r['pointer_address'], preset_count=len(users) if g not in (21,31) else None,
                              wrestlers=' | '.join(dict.fromkeys(u[2] for u in users)),
                              status='Length control' if g in (21,31) else 'Independent lock unverified'))
            for row,slot,name,title in users:
                owners.append(dict(group_id=g, menu_index=choice, roster_index=row, slot=slot,
                                   wrestler=name, costume=title))
    expected = dict(moves=557,move_locks=11,arenas=7,doors=31,costumes=256,costume_locks=19,parts=1016)
    if any(len(tables[k])!=v for k,v in expected.items()) or len({r['internal_id'] for r in costumes})!=64:
        raise ValueError('Unexpected table sizes')
    return tables


def write(tables, out):
    out.mkdir(parents=True,exist_ok=True)
    path=out/'WCW_Unlocks.sqlite'
    with sqlite3.connect(':memory:') as db:
        for name, rows in tables.items():
            fields=list(rows[0])
            columns=', '.join(f'"{k}" '+('INTEGER' if any(isinstance(r[k],int) for r in rows) else 'TEXT') for k in fields)
            db.execute(f'CREATE TABLE "{name}" ({columns})')
            db.executemany(f'INSERT INTO "{name}" VALUES ({",".join("?" for _ in fields)})',[tuple(r.values()) for r in rows])
            with (out/(name+'.csv')).open('w',newline='',encoding='utf-8') as target:
                writer=csv.DictWriter(target,fieldnames=fields,lineterminator='\n')
                writer.writeheader()
                writer.writerows(rows)
        db.execute('CREATE UNIQUE INDEX part_keys ON parts(group_id,menu_index)')
        db.execute('CREATE UNIQUE INDEX outfit ON costumes(roster_index,slot)')
        db.execute('CREATE INDEX part_usage ON preset_links(group_id,menu_index)')
        db.commit()
        with sqlite3.connect(path) as disk:
            db.backup(disk)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('assets',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    write(build(args.assets),args.output)
