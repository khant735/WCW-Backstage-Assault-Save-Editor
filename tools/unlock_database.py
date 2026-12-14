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
                              record_offset=pos,payload_bytes=size,native_format=fmt,
                              payload_sha256=hashlib.sha256(blob[pos+8:pos+8+size]).hexdigest()))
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


def identity_index(tables, folder, pch, f, game):
    roster = tables['roster']
    by_id = {r['internal_id']: r for r in roster}
    identities = tables['identities'] = []
    # The two string pointers describe one record. Costume nicknames are scoped
    # to an exact slot, even when two outfits share a lock.
    for i, r in enumerate(roster):
        pos = 12+508*i
        short = read_string(pch, 0x7f10+struct.unpack_from('<I', pch, pos)[0])
        code = pch[pos+503:pos+506].decode('ascii')
        if code[1:].lower()+'.cat' != r['archive']:
            raise ValueError(code)
        custom = short.startswith('CUSTOM ')
        for c in tables['costumes'][4*i:4*i+4]:
            slot, title = c['slot'], c['costume']
            alias, kind, evidence = title, 'Costume', 'FLUFF outfit label'
            if custom:
                alias, kind = tables['costumes'][4*i]['costume'], 'Custom template'
            elif i == 58:
                alias = ['B/W STING','WOLFPAC STING','SURFER STING','SURFER STING'][slot]
                kind, evidence = 'Persona', 'Outfit and selected paint or pants'
            elif i == 29 and slot:
                alias, kind = ('HOLLYWOOD HOGAN' if slot == 1 else 'CLASSIC HOGAN'), 'Persona'
            elif i in (10,45,47) and slot >= 2:
                alias, kind = {10:'CLASSIC LASH',45:'SKYE',47:'CLASSIC REY'}[i], 'Persona'
            elif title.startswith(('nWo ', 'CREATIVE CONTROL','3 COUNT','TRIPLE THREAT','HARLEM HEAT','OUTSIDERS')):
                kind = 'Faction attire'
            elif title in ('BIG SEXY','SLAPNUTS'):
                kind = 'Nickname attire'
            identities.append(dict(persona=alias,kind=kind,wrestler=r['wrestler'],short_name=short,
                roster_index=i,internal_id=r['internal_id'],code=code,slot=slot,costume=title,
                outfit_archive=c['archive'],animation_archive=r['archive'],evidence=evidence,
                pch_record=hex(pos),label_pointer=hex(0x80104410+16*r['internal_id']+4*slot)))
    labels = tables['other_names'] = []
    for kind, start, count in [('Nickname',0x51460,62),('Resource key',0x51628,48),('Generic',0x516f8,1)]:
        for off in range(start,start+4*count,4):
            addr = struct.unpack_from('<I', f, off)[0]
            labels.append(dict(label=read_string(f,addr-BASE),kind=kind,fluff_offset=hex(off),
                string_address=hex(addr),score=None,byte_26=None,possible_id_match=None))
    for i in range(10):
        off = 0x6a08+28*i
        score = struct.unpack_from('<I',f,off)[0]
        value = f[off+26]
        labels.append(dict(label=read_string(f, off+4),kind='Default score',fluff_offset=hex(off),
            string_address=hex(BASE+off+4),score=score,byte_26=value,possible_id_match=by_id[value]['wrestler']))

    media = tables['media_index'] = []
    hashes = {'FE_MAIN':'8b6f0b2a9a652822ed3530dfe34297d19972d2afa82b154b7a640c19673f66df',
              'FE_PINUP':'929e8259ad4ff940e0660e6550d13644eeee2c505cf3d959c13fdc726b3f03a0',
              'MOD3D':'b43e5f559290088a0062ba566b6e57a3fa5dbfac65afa0000b8ec018124061bb'}
    for source,digest in hashes.items():
        path = folder/(source+'.BIG')
        if not path.exists():
            continue
        for order,name,blob in big_members(checked(path,digest)):
            if source!='FE_PINUP' and name.lower()!={'FE_MAIN':'portrait.psh','MOD3D':'caw_test.psh'}[source]:
                continue
            if blob[:4]!=b'SHPP':
                raise ValueError(name)
            for j in range(struct.unpack_from('<I',blob,8)[0]):
                tag,offset=struct.unpack_from('<4sI',blob,16+8*j)
                tag=tag.decode('ascii').strip(' \0')
                key = Path(name).stem if source=='FE_PINUP' else tag
                ident=int(key) if key.isdigit() and source!='MOD3D' else None
                row=by_id.get(ident,{})
                if source=='FE_MAIN' and row and j!=row['portrait_ordinal']:
                    raise ValueError(tag)
                kind='Test texture' if source=='MOD3D' else ('Numeric ID' if row else 'Unassigned graphic')
                media.append(dict(label=key,kind=kind,archive=path.name,file=name,member=order,
                    ordinal=j,tag=tag,offset=hex(offset),internal_id=ident,wrestler=row.get('wrestler')))
    if not media:
        del tables['media_index']

    # Catalogue family hints from native/vulkan/animation/wcw_caw_candidate_families.hpp.
    families = {"PANTS":"pants0","SHIRT":"tshir0","BOOTS":"boots0","L ARM TATTOO":"tatar0","FACIAL HAIR":"faceh0","MASKS / PAINT":"masks0","BACK TATTOO":"tatba0","TORSO":"abs__0","CHEST TATTOO":"tatch0","L LEG TATTOO":"tatle0","SHIRT LOGO":"lgoch0","HEADGEAR":"headb0","WRIST TAPE":"armmi0","GLOVES":"glove0","PANT PATTERN":"pantp0","NECKTIE":"neckt0","BELT":"belts0","SUNGLASSES":"glass0","JACKET":"jacke0","L KNEEPAD":"kneep0","R KNEEPAD":"kneep1","PIERCING":"earri0","BANGS":"bangs0","BACK OF NECK":"tatne0","ELBOW PADS":"elbwp0","ARM BANDS":"armba0","PANTS LOGO":"lgobu0"}
    catalog = folder/'CAW_PSX.BIG'
    files = {}
    if catalog.exists():
        for _,name,blob in big_members(checked(catalog,'cee52f3f72df8d7f6d20d2d10abfb88a728864449038e0a6c9b505d5e24bb297')):
            files[name.lower()] = (name,hashlib.sha256(blob).hexdigest())
    stored = defaultdict(set)
    for t in tables.get('texture_layers',[]):
        stored[t['stored_sha256']].add(t['texture'])
    hints = defaultdict(list)
    for p in tables['parts']:
        prefix = families.get(p['category'])
        idx = p['menu_index']
        candidates=[]
        if prefix and idx is not None:
            banks = [prefix] if prefix.startswith('kneep') else [prefix[:-1]+str(x) for x in range(2)]
            candidates=[files[b+suffix] for b in banks for suffix in [f'{idx:02x}.pup'] if b+suffix in files]
        for name,_ in candidates:
            hints[name].append(f"{p['category']} {idx} / {p['part']}")
        p['candidate_files']=' | '.join(n for n,_ in candidates)
        p['identical_layers']=' | '.join(sorted({n for _,digest in candidates for n in stored[digest]}))
        p['preset_usage']=('Control' if p['preset_count'] is None else
                           'Selected' if p['preset_count'] else 'No preset selection')

    if files:
        tables['caw_files'] = [dict(texture=name, candidate_selectors=' | '.join(hints[name]),
            identical_layers=' | '.join(sorted(stored[digest])),stored_sha256=digest)
            for name,digest in sorted(files.values()) if name.lower().endswith('.pup')]

    # Historical research watchlist plus additional search leads. Never create a
    # roster row, character bit or unlock condition from these associations.
    leads = tables['identity_leads'] = []
    sources={'wrestler.pch':pch.upper(),'FLUFF.OVR':f.upper(),'GAME.OVR':game.upper()}
    if (folder/'SLUS_012.74').exists():
        sources['SLUS_012.74']=checked(folder/'SLUS_012.74','95c493bbe03038b6d876ee510c6977dd67041a196d8b50211380749dfff9ca37').upper()
    def reference(name):
        with (RES/'unlocks'/name).open(encoding='utf-8',newline='') as file:
            return list(csv.DictReader(file))

    def owner(value):
        if value == '':
            return {}
        if not 0 <= int(value) < len(roster):
            raise ValueError(value)
        return roster[int(value)]

    history=reference('history_reference.csv')
    index={name.casefold():row for row in history
           for name in [row['research_name'],*row['aliases'].split(' | ')] if name}
    mayhem=tables['mayhem_comparison']=[]
    mayhem_rows=reference('mayhem_reference.csv')
    if len({m['mayhem_name'] for m in mayhem_rows})!=56 or len(mayhem_rows)!=56:
        raise ValueError('Mayhem reference list')
    for row in mayhem_rows:
        person=row['mayhem_name']
        r=owner(row['roster_index'])
        h=index.get(person.casefold())
        if h and h['roster_index']!=row['roster_index']:
            raise ValueError(person)
        if not h:
            h=dict(research_name=person,aliases='',roster_index=row['roster_index'],
                   context='Mayhem comparison',move_ids='',part_keys='',source='Mayhem')
            history.append(h)
        mayhem.append(dict(mayhem_name=person,listed_hidden=int(row['listed_hidden']),
            status='Existing identity' if r else 'No roster match',wrestler=r.get('wrestler'),
            roster_index=r.get('roster_index'),internal_id=r.get('internal_id'),
            archive=r.get('archive'),research_name=h['research_name'],aliases=h['aliases']))
    parts={(p['group_id'],p['menu_index']):p for p in tables['parts']}
    for h in history:
        person=h['research_name']
        r=owner(h['roster_index'])
        terms=[person,*h['aliases'].split(' | ')]
        hits=[]
        for term in terms:
            needle=term.upper().encode('ascii')
            if len(needle)>=3:
                hits.extend(f'{term} / {k} {hex(v.index(needle))}' for k,v in sources.items() if needle in v)
        clues=[(int(mid),{}) for mid in h['move_ids'].split()]
        clues.extend((None,parts[tuple(map(int,key.split('/')))]) for key in h['part_keys'].split())
        for mid,part in clues or [(None,{})]:
            m=tables['moves'][mid] if mid is not None else {}
            clips=[c for c in tables['cat_records'] if c['move_id']==mid]
            status='Existing identity' if r else ('Unverified association' if m or part else 'Watchlist only')
            leads.append(dict(search_name=person,status=status,wrestler=r.get('wrestler'),
                roster_index=r.get('roster_index'),internal_id=r.get('internal_id'),aliases=h['aliases'],
                clue=part.get('part') or m.get('animation'),move_id=mid,move=m.get('name'),
                group_id=part.get('group_id'),menu_index=part.get('menu_index'),preset_count=part.get('preset_count'),
                default_users=m.get('default_users') if m else part.get('wrestlers'),
                clips=' | '.join(f"{c['archive']} #{c['ordinal']}" for c in clips),
                candidate_files=part.get('candidate_files'),context=h['context'],source=h['source'],
                first_ascii_hits=' | '.join(hits),checked_files=', '.join(sources)))


def audit_roster(tables, folder, pch, data, presets):
    audit=tables['roster_audit']=[]
    def check(scope,observed,expected):
        if observed!=expected:
            raise ValueError(f'{scope}: {observed} vs {expected}')
        audit.append(dict(scope=scope,result=str(observed),status='Verified'))
    check('wrestler.pch magic, record count and stride',struct.unpack_from('<4sII',pch),(b'KCHR',64,508))
    check('Roster IDs cover 0 through 63 exactly',sorted(r['internal_id'] for r in tables['roster'])==list(range(64)),True)
    names={r['archive'] for r in tables['roster']}
    cats=[n.lower() for _,n,_ in big_members(data) if len(n)==6 and n.lower().endswith('.cat') and n[:2].isalpha()]
    check('Distinct roster archive names',len(names),64)
    check('Two-letter CAT inventory equals roster',sorted(cats)==sorted(names),True)
    check('Costume selector bytes (256 x 246)',len(presets),256*246)
    if (folder/'COSTUMES.BIG').exists():
        actual=sorted(n.lower() for _,n,_ in big_members((folder/'COSTUMES.BIG').read_bytes()))
        check('Costume inventory equals roster times four',actual==sorted(c['archive'] for c in tables['costumes']),True)
    if (folder/'CAW_DATA.BIG').exists():
        blob=checked(folder/'CAW_DATA.BIG','f3f3aa6bacedf7b11889838d0743bad7fd2aef3e6ad29e7395928e46c86a702f')
        assets={n:b for _,n,b in big_members(blob)}
        colors={n:b for _,n,b in big_members(assets['cawbin.big'])}['cawcolor.bin']
        check('wrestler.bin bytes after offset 140 equal presets followed by cawcolor.bin',
              assets['wrestler.bin'][140:]==presets+colors,True)
    for archive in ['FE_MAIN.BIG','FE_PINUP.BIG']:
        if (folder/archive).exists():
            ids=sorted(m['internal_id'] for m in tables['media_index'] if m['archive']==archive and m['internal_id'] is not None)
            check(archive+' numeric IDs equal named roster',ids==sorted(r['internal_id'] for r in tables['roster']
                  if not r['wrestler'].startswith('CUSTOM ')),True)
    # Compare the exact payload, excluding the per-record ID and length header.
    by_hash=defaultdict(set)
    for c in tables['cat_records']:
        if c['payload_bytes']:
            by_hash[c['payload_sha256']].add(c['move_id'])
    for c in tables['cat_records']:
        ids=sorted(by_hash[c['payload_sha256']]-{c['move_id']})
        c['same_payload_other_ids']=' | '.join(str(i) for i in ids)
        c['matched_moves']=' | '.join(tables['moves'][i]['name'] for i in ids if i<len(tables['moves']))
    groups=defaultdict(list)
    for c in tables['cat_records']:
        if c['payload_bytes']:
            groups[c['payload_sha256']].append(c)
    tables['payload_groups']=[dict(payload_sha256=digest,payload_bytes=records[0]['payload_bytes'],
        move_ids=' | '.join(map(str,sorted(by_hash[digest]))),copies=len(records),
        locations=' | '.join(f"{c['archive']}#{c['ordinal']}={c['move_id']}" for c in records))
        for digest,records in sorted(groups.items())]
    inventory=tables['move_inventory']=[]
    for m in tables['moves']:
        mid=m['move_id']
        records=[c for c in tables['cat_records'] if c['move_id']==mid]
        related=sorted({l['move_id'] for l in tables['move_links'] if l['linked_id']==mid})
        inventory.append(dict(move_id=mid,name=m['name'],animation=m['animation'],
            assignment='Assigned' if m['default_users'] else 'No direct default assignment',
            default_users=m['default_users'],referenced_by=' | '.join(map(str,related)),
            roster_archives=' | '.join(sorted({c['archive'] for c in records if c['archive'] in names})),
            other_archives=' | '.join(sorted({c['archive'] for c in records if c['archive'] not in names})),
            distinct_payloads=len({c['payload_sha256'] for c in records if c['payload_bytes']}),
            lock_index=m['lock_index']))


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
    from doorways import arena_order
    game_arenas = arena_order(arenas, game)
    doors = tables['doors'] = []
    for i in range(31):
        obj = struct.unpack_from('<H',game,0x800E9F80-BASE+2*i)[0]
        link = struct.unpack_from('<H',game,0x800E9FC0-BASE+2*i)[0]
        dest = struct.unpack_from('<b',game,0x800EA118-BASE+i)[0]
        target = game_arenas[dest]['arena_id'] if obj and dest>=0 else None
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
    identity_index(tables,folder,pch,f,game)
    audit_roster(tables,folder,pch,data,presets)
    from arena_objects import decode
    model_members = big_members(checked(folder/'MOD3D.BIG',
        'b43e5f559290088a0062ba566b6e57a3fa5dbfac65afa0000b8ec018124061bb')) if (folder/'MOD3D.BIG').exists() else None
    decode(tables, game, model_members, f)
    from doorways import decode as decode_doorways
    decode_doorways(tables, game)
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
            CREATE UNIQUE INDEX doorway_key ON doorways(doorway_id);
            CREATE UNIQUE INDEX door_side_key ON doors(object_id);
            CREATE UNIQUE INDEX object_key ON arena_objects(object_id);
            CREATE UNIQUE INDEX room_key ON arena_rooms(arena_id,room_index);
            CREATE UNIQUE INDEX placement_key ON arena_placements(arena_id,room_index,ordinal);
            CREATE INDEX placement_object ON arena_placements(object_id);
            CREATE VIEW weapon_placements AS
                SELECT p.*,o.linked_object_id,o.multiplier_27,o.field_0b
                FROM arena_placements p JOIN arena_objects o USING(object_id)
                WHERE o.interactive=1 AND o.animation_class<>0;
            CREATE VIEW weapon_moves AS
                SELECT o.object_id,o.model_id,o.animation_family,o.placements,d.action,d.move_id,d.move_name,d.animation
                FROM weapon_objects o JOIN weapon_animation_dispatch d USING(animation_class);
            CREATE VIEW door_placements AS
                SELECT p.*,d.row_id,d.destination_raw,d.destination_arena_id,d.destination_game_arena_id,
                       d.destination_room_index,d.cross_arena,d.raw_link_matches,d.nearest_spawn_side,
                       d.spawn_a_x,d.spawn_a_z,d.spawn_b_x,d.spawn_b_z,
                       d.runtime_address,d.runtime_mask,d.spawn_distance_sq_x4
                FROM arena_placements p JOIN doors d USING(object_id) WHERE d.object_id<>0;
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
            CREATE UNIQUE INDEX identity_slot ON identities(roster_index,slot);
            CREATE VIEW persona_outfits AS
                SELECT i.*,c.body,c.hair,c.palette,c.skin_bank,c.save_offset AS costume_offset,
                       c.mask AS costume_mask,r.save_offset AS character_offset,r.mask AS character_mask,
                       r.portrait_ordinal,r.same_number_xa,r.preset_group
                FROM identities i JOIN costumes c USING(roster_index,slot) JOIN roster r USING(roster_index);
            CREATE VIEW persona_moves AS
                SELECT i.persona,i.short_name,i.slot,i.costume,a.* FROM identities i
                JOIN assigned_moves a USING(roster_index);
            CREATE VIEW historical_outfits AS
                SELECT DISTINCT l.search_name,l.aliases,p.* FROM identity_leads l
                JOIN persona_outfits p USING(roster_index);
            CREATE VIEW lead_clips AS
                SELECT l.search_name,l.status,l.clue,l.default_users,c.*
                FROM identity_leads l JOIN cat_records c USING(move_id);
            CREATE VIEW lead_parts AS
                SELECT l.search_name,l.status AS identity_status,p.* FROM identity_leads l
                JOIN parts p USING(group_id,menu_index);
            CREATE VIEW unlisted_clips AS
                SELECT c.* FROM cat_records c LEFT JOIN moves m USING(move_id) WHERE m.move_id IS NULL;
            CREATE VIEW moveset_summary AS
                SELECT a.roster_index,a.wrestler,a.move_id,a.name,a.animation,a.archive,a.ordinal,
                       group_concat(a.field) AS fields,
                       (SELECT count(DISTINCT f.roster_index) FROM move_fields f WHERE f.move_id=a.move_id) AS default_users
                FROM assigned_moves a GROUP BY a.roster_index,a.move_id,a.ordinal;
            CREATE INDEX fields_by_move ON move_fields(move_id);
        """)
        if 'texture_layers' in tables:
            if 'caw_files' in tables:
                db.execute('''CREATE VIEW caw_texture_users AS
                    SELECT f.texture AS caw_texture,f.candidate_selectors,t.texture AS costume_texture,
                           i.roster_index,i.wrestler,i.persona,i.slot,i.costume,i.outfit_archive
                    FROM caw_files f LEFT JOIN texture_layers t USING(stored_sha256)
                    LEFT JOIN identities i USING(roster_index,slot)''')
            db.execute('CREATE INDEX texture_match ON texture_layers(stored_sha256)')
            db.execute("""CREATE VIEW texture_users AS
                SELECT t.texture,t.stored_sha256,t.ordinal,c.roster_index,c.wrestler,c.slot,c.costume,c.archive
                FROM texture_layers t JOIN costumes c USING(roster_index,slot)""")
        if db.execute('SELECT count(*) FROM assigned_moves WHERE ordinal IS NULL').fetchone()[0]:
            raise ValueError('Unresolved animation reference')
        if db.execute('SELECT count(*) FROM related_clips WHERE archive IS NULL').fetchone()[0]:
            raise ValueError('Unresolved linked clip')
        for name,order in [('weapon_placements','arena_id,room_index,ordinal'),
                           ('weapon_moves','object_id,move_id,action'),
                           ('door_placements','arena_id,room_index,ordinal')]:
            cursor=db.execute(f'SELECT * FROM {name} ORDER BY {order}')
            with (out/(name+'.csv')).open('w',newline='',encoding='utf-8') as target:
                writer=csv.writer(target,lineterminator='\n')
                writer.writerow([field[0] for field in cursor.description])
                writer.writerows(cursor)
        db.commit()
        with sqlite3.connect(path) as disk:
            db.backup(disk)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('assets',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    write(build(args.assets),args.output)
