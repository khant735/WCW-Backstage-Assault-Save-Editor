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


def big_members(blob):
    if blob[:4]!=b'BIGF':
        raise ValueError('Expected BIGF')
    cursor=16
    for ordinal in range(struct.unpack_from('>I',blob,8)[0]):
        start,size=struct.unpack_from('>II',blob,cursor)
        end=blob.index(b'\0',cursor+8)
        yield ordinal,blob[cursor+8:end].decode('ascii'),blob[start:start+size]
        cursor=end+1


def cross_reference(tables,folder,pch,data,presets):
    source=checked(RES/'moveset_presets.bin','f6b71e39272ad5fc8a34a9e83756c6b217fe33c84dcbff0ce483b167ebc16de6')
    moves=tables['moves']
    clips=tables['cat_records']=[]
    available=defaultdict(set)
    for _,filename,blob in big_members(data):
        if not filename.lower().endswith('.cat'):
            continue
        archive=filename.lower()
        count=struct.unpack_from('<I',blob)[0]
        base=4+4*count
        for ordinal,rel in enumerate(struct.unpack_from(f'<{count}I',blob,4)):
            pos=base+rel
            mid,size=struct.unpack_from('<II',blob,pos)
            if pos+8+size>len(blob):
                raise ValueError(archive)
            fmt=blob[pos+9] if size>=8 and blob[pos+9] in (5,6) else None
            if fmt:
                available[archive].add(mid)
            clips.append(dict(archive=archive,ordinal=ordinal,move_id=mid,
                              record_offset=pos,payload_bytes=size,native_format=fmt))
    fields=tables['move_fields']=[]
    roster=tables['roster']=[]
    by_preset=defaultdict(list)
    assigned=defaultdict(list)
    for row in range(64):
        r=pch[12+508*row:520+508*row]
        costume=tables['costumes'][4*row]
        archive=r[504:506].decode('ascii').lower()+'.cat'
        packed=r[42:350]+r[494:496]
        if packed!=source[row*310:row*310+310]:
            raise ValueError(f'Preset mismatch for row {row}')
        by_preset[packed].append(row)
        ids=struct.unpack('<155H',packed)
        distinct=set(ids)-{0,65535}
        if not distinct<=available[archive]:
            raise ValueError(f'Missing assigned clip in {archive}')
        for i,mid in enumerate(ids):
            fields.append(dict(roster_index=row,field=i,raw_value=mid,
                               move_id=mid if mid in distinct else None,
                               pch_relative=494 if i==154 else 42+2*i,
                               caw_relative=0x36+2*i))
        for mid in distinct:
            assigned[mid].append(row)
        offset,mask=bit(0x280,costume['internal_id'])
        roster.append(dict(roster_index=row,wrestler=costume['wrestler'],internal_id=costume['internal_id'],
                           save_offset=offset,mask=mask,archive=archive,distinct_moves=len(distinct),
                           extra_move_id=ids[-1],extra_move=moves[ids[-1]]['name'],
                           preset_group=by_preset[packed][0],shared_with=''))
    with (RES/'unlocks'/'media_ids.csv').open(newline='') as source:
        media={int(x['internal_id']):x for x in csv.DictReader(source)}
    for entry in roster:
        meta=media[entry['internal_id']]
        entry['portrait_ordinal']=int(meta['portrait_ordinal']) if meta['portrait_ordinal'] else None
        entry['same_number_xa']=meta['same_number_xa'] or None
    links=tables['move_links']=[]
    for mid in range(len(moves)):
        for j,other in enumerate(struct.unpack_from('<4H',pch,0x9654+28*mid+14)):
            if other!=65535:
                links.append(dict(move_id=mid,field_offset=14+j*2,linked_id=other,
                                  linked_name=moves[other]['name'],in_base=int(other in available['base.cat'])))
    for rows in by_preset.values():
        for row in rows:
            roster[row]['shared_with']=' | '.join(roster[j]['wrestler'] for j in rows if j!=row)
    for move in moves:
        mid=move['move_id']
        move['default_users']=' | '.join(roster[i]['wrestler'] for i in assigned.get(mid,[]))
        link=struct.unpack_from('<H',pch,0x9654+28*mid+14)[0]
        move['linked_id']=None if link==65535 else link
        move['linked_name']=None if link==65535 else read_string(pch,0xd344+struct.unpack_from('<I',pch,0x9654+28*link)[0])
    if len(clips)!=4757 or len(assigned)!=221 or len(by_preset)!=62 or any(m['default_users'] for m in tables['move_locks']):
        raise ValueError('Unexpected USA roster cross-reference')
    # Optional appearance archive checks preserve the original three-file workflow.
    body=[1,5,3,1,2,4,7,6]
    hair=[0,0,*range(1,15),0,2,0,0,0,*range(20,30),20]
    for outfit in tables['costumes']:
        i=4*outfit['roster_index']+outfit['slot']
        p=presets[246*i:246*i+246]
        outfit.update(body=f'caw{body[p[0]]}0.v3o',hair=f'hair{hair[p[3]]}0.v3o',
                      skin_bank=1 if p[0]<6 else 2,palette=f'SKINT10{p[1]:X}.pal')
    if (folder/'MOD3D.BIG').exists():
        model=checked(folder/'MOD3D.BIG','b43e5f559290088a0062ba566b6e57a3fa5dbfac65afa0000b8ec018124061bb')
        names={name.lower() for _,name,_ in big_members(model)}
        if any(r[k] not in names for r in tables['costumes'] for k in ['body','hair']):
            raise ValueError('Model reference')
    if (folder/'COSTUMES.BIG').exists():
        outfits=checked(folder/'COSTUMES.BIG','8d9b7943dc587358de09915fc3531ec49ae0ec0fc08e5bdd25f3319b4fce64dc')
        archives={name.lower():b for _,name,b in big_members(outfits)}
        layers=tables['texture_layers']=[]
        for outfit in tables['costumes']:
            for ordinal,name,raw in big_members(archives[outfit['archive']]):
                if name.lower().endswith('.pup'):
                    layers.append(dict(roster_index=outfit['roster_index'],slot=outfit['slot'],ordinal=ordinal,
                                       texture=name,stored_sha256=hashlib.sha256(raw).hexdigest()))
        if len(layers)!=4241:
            raise ValueError('Texture inventory')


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
    cross_reference(tables,folder,pch,data,presets)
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
        db.executescript("""
            CREATE UNIQUE INDEX roster_row ON roster(roster_index);
            CREATE UNIQUE INDEX character_id ON roster(internal_id);
            CREATE UNIQUE INDEX move_key ON moves(move_id);
            CREATE UNIQUE INDEX field_key ON move_fields(roster_index,field);
            CREATE UNIQUE INDEX clip_key ON cat_records(archive,ordinal);
            CREATE INDEX archive_move ON cat_records(archive,move_id);
            CREATE VIEW assigned_moves AS
                SELECT r.roster_index,r.wrestler,r.internal_id,r.archive,f.field,m.move_id,m.name,m.animation,
                       m.linked_id,m.linked_name,c.ordinal,c.native_format
                FROM roster r JOIN move_fields f USING(roster_index) JOIN moves m USING(move_id)
                LEFT JOIN cat_records c ON c.archive=r.archive AND c.move_id=m.move_id;
            CREATE VIEW related_clips AS
                SELECT DISTINCT r.roster_index,r.wrestler,f.move_id,l.field_offset,l.linked_id,l.linked_name,
                       c.archive,c.ordinal,c.native_format
                FROM roster r JOIN move_fields f USING(roster_index) JOIN move_links l USING(move_id)
                LEFT JOIN cat_records c ON c.move_id=l.linked_id AND c.archive IN (r.archive,'base.cat');
            CREATE VIEW outfit_parts AS
                SELECT c.roster_index,c.wrestler,c.slot,c.costume,c.archive,c.body,c.hair,c.palette,
                       p.group_id,p.category,p.menu_index,p.part
                FROM costumes c JOIN preset_links l USING(roster_index,slot)
                JOIN parts p USING(group_id,menu_index);
        """)
        db.executescript("""
            CREATE VIEW moveset_summary AS
                SELECT a.roster_index,a.wrestler,a.move_id,a.name,a.animation,a.archive,a.ordinal,
                       group_concat(a.field) AS fields,
                       (SELECT count(DISTINCT f.roster_index) FROM move_fields f WHERE f.move_id=a.move_id) AS default_users
                FROM assigned_moves a GROUP BY a.roster_index,a.move_id,a.ordinal;
            CREATE INDEX fields_by_move ON move_fields(move_id);
        """)
        if 'texture_layers' in tables:
            db.execute('CREATE INDEX texture_match ON texture_layers(stored_sha256)')
            db.execute("""CREATE VIEW texture_users AS
                SELECT t.texture,t.stored_sha256,t.ordinal,c.roster_index,c.wrestler,c.slot,c.costume,c.archive
                FROM texture_layers t JOIN costumes c USING(roster_index,slot)""")
        if db.execute('SELECT count(*) FROM assigned_moves WHERE ordinal IS NULL').fetchone()[0]:
            raise ValueError('Unresolved animation reference')
        if db.execute('SELECT count(*) FROM related_clips WHERE archive IS NULL').fetchone()[0]:
            raise ValueError('Unresolved linked clip')
        db.commit()
        with sqlite3.connect(path) as disk:
            db.backup(disk)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('assets',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    write(build(args.assets),args.output)
