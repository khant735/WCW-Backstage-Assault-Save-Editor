"""Decode SLUS-01274 gameplay object definitions and room placements.

Only metadata is emitted; no game geometry, texture or executable bytes are exported.
The weapon family is traced through the actual held-object animation dispatch.
"""
from collections import Counter, defaultdict
import struct

BASE = 0x800B1B20
OBJECTS = 0x800EFC98
ROOMS = 0x800F4D28
FAMILIES = {0: 'None', 1: 'Bat', 2: 'Chair', 3: 'Box'}
ACTIONS = {
    0x800E9E90: 'Walk forward', 0x800E9E98: 'Walk backward',
    0x800E9EA0: 'Shuffle', 0x800E9EA8: 'Movement lookup A',
    0x800E9EB0: 'Movement lookup B', 0x800E9EB8: 'Ready stance',
    0x800E9EC0: 'Side swing', 0x800E9EC8: 'Stab',
    0x800E9ED0: 'Overhead', 0x800E9ED8: 'Overhead (downed opponent)',
    0x800E9EE0: 'Drop', 0x800E9EE8: 'Pick up', 0x800E9EF0: 'Wall pickup',
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def decode(tables, game, model_members=None, fluff=None):
    """Add object/room and optional BSE tables to the unlock database.

    game is a hash-verified original GAME.OVR. model_members is the iterable
    of (ordinal, name, payload) from hash-verified MOD3D.BIG, or None.
    """
    def unpack(address, fmt='<I'):
        off = address - BASE
        require(0 <= off <= len(game) - struct.calcsize(fmt),
                f'GAME pointer outside overlay: {address:#x}')
        return struct.unpack_from(fmt, game, off)

    objects = tables['arena_objects'] = []
    for i in range(170):
        a = OBJECTS + i * 40
        model, ident, family, b7, b8, b9, b10, b11, kind, b13, linked = unpack(a, '<IH8BH')
        require(ident == i and family in FAMILIES and kind in (1, 5, 6)
                and (linked == 65535 or linked < 170), f'Object definition {i}')
        objects.append(dict(object_id=i, definition_address=f'0x{a:08X}',
                            model_id=model, animation_class=family, animation_family=FAMILIES[family],
                            object_kind=kind, interactive=int(kind in (5, 6)),
                            field_07=b7, field_08=b8, field_09=b9, field_0a=b10, field_0b=b11,
                            field_0d=b13, linked_object_id=None if linked == 65535 else linked,
                            field_14=f'0x{unpack(a+20)[0]:08X}',
                            multiplier_27=unpack(a+39, '<B')[0],
                            placements=0, arenas='', bse_archives=''))

    room_rows = tables['arena_rooms'] = []
    placements = tables['arena_placements'] = []
    occurrence = Counter()
    areas = defaultdict(set)
    door_ids = {r['object_id']: r for r in tables['doors'] if r['object_id']}
    meshes = defaultdict(list)
    by_game = {a['game_arena_id']: a for a in tables['arenas']}
    if model_members is not None:
        bse_rows = tables['arena_bse_models'] = []
        for _, name, blob in model_members:
            if not name.lower().endswith('.bse'):
                continue
            level = int(name[5:-4])
            require(1 <= level <= 7 and len(blob) >= 16, name)
            tag, count, reserved, start = struct.unpack_from('<4I', blob)
            require(tag == 186 and reserved == 0 and start == 16 and
                    0 < count <= (len(blob)-start)//12, name)
            records = [struct.unpack_from('<HHII', blob, start + i*12) for i in range(count)]
            for i, (model, reference, reserved, offset) in enumerate(records):
                end = records[i+1][3] if i+1 < count else len(blob)
                require(reserved == 0 and start+count*12 <= offset < end <= len(blob)
                        and end-offset >= 56 and blob[offset:offset+4] in (b'\x32\x71\x01\x00', b'\x33\x71\x01\x00'), name)
                require(not reference or (reference <= i and records[reference-1][0] == model
                                          and records[reference-1][1] == 0), f'{name} reference {i}')
                triangles, quads, vertices, flags = struct.unpack_from('<4H', blob, offset+4)
                row = dict(arena_id=by_game[level-1]['arena_id'], game_arena_id=level-1, arena=by_game[level-1]['name'], archive=name, model_id=model, ordinal=i,
                           table_offset=start+i*12, data_offset=offset, span_bytes=end-offset,
                           base_ordinal=reference-1 if reference else None,
                           tag=f'0x{struct.unpack_from("<I", blob, offset)[0]:08X}',
                           triangles=triangles, quads=quads, vertices=vertices,
                           header_field_0a=flags)
                bse_rows.append(row)
                meshes[level-1, model].append(row)
        require(len(bse_rows) == 363 and len({r['model_id'] for r in bse_rows}) == 132
                and len({r['archive'] for r in bse_rows}) == 7, 'BSE count')

    for gi, arena in sorted(by_game.items()):
        ai = arena['arena_id']
        root = ROOMS + gi * 16
        count = unpack(root)[0]
        require(1 <= count <= 3, 'Room count')
        for room in range(count):
            p = unpack(root+4+room*4)[0]
            mesh, model = unpack(p, '<2I')
            first_count, first_ptr, object_count, object_ptr, extra_count, extra_ptr = unpack(p+8, '<6I')
            require(mesh == 237 + len(room_rows) and model == 168 and
                    first_count == extra_count == 0 and object_count > 0, 'Room descriptor')
            room_rows.append(dict(arena_id=ai, game_arena_id=gi, arena=arena['name'], room_index=room,
                                  room_address=f'0x{p:08X}', room_model_id=mesh,
                                  bse=f'Level{gi+1}.bse', object_count=object_count,
                                  placement_address=f'0x{object_ptr:08X}'))
            if model_members is not None:
                require((gi, mesh) in meshes, 'Room model missing')
            for j in range(object_count):
                address = object_ptr+14*j
                oid, raw1, x, y, z, r8, r10, r12 = unpack(address, '<BB6h')
                require(oid < len(objects), 'Placement object id')
                obj = objects[oid]
                occurrence[oid] += 1
                areas[oid].add(ai)
                door = door_ids.get(oid)
                found = meshes.get((gi, obj['model_id']), [])
                if obj['animation_class'] and model_members is not None:
                    require(found, f'Missing weapon-family model {oid} in Level{gi+1}')
                placements.append(dict(arena_id=ai, game_arena_id=gi, arena=arena['name'], room_index=room, ordinal=j,
                                       placement_address=f'0x{address:08X}', object_id=oid,
                                       model_id=obj['model_id'], animation_class=obj['animation_class'],
                                       animation_family=obj['animation_family'], object_kind=obj['object_kind'],
                                       interactive=obj['interactive'], raw_01=raw1, x=x, y=y, z=z,
                                       raw_08=r8, raw_0a=r10, raw_0c=r12,
                                       bse_ordinals=' | '.join(str(r['ordinal']) for r in found)
                                       if model_members is not None else None,
                                       linked_door_id=door['linked_id'] if door else None,
                                       door_destination=door['destination'] if door else None,
                                       door_status=door['status'] if door else None))
    for o in objects:
        i = o['object_id']
        o['placements'] = occurrence[i]
        o['arenas'] = ' | '.join(tables['arenas'][a]['name'] for a in sorted(areas[i]))
        o['bse_archives'] = (' | '.join(f'Level{a+1}.bse' for a in range(7)
                                      if (a, o['model_id']) in meshes)
                             if model_members is not None else None)
    dispatch = tables['weapon_animation_dispatch'] = []
    move = {r['move_id']: r for r in tables['moves']}
    for address, action in ACTIONS.items():
        for family, mid in enumerate(unpack(address, '<4h')):
            require(mid in move, 'Dispatch move')
            dispatch.append(dict(table_address=f'0x{address:08X}', action=action,
                                 animation_class=family, animation_family=FAMILIES[family],
                                 move_id=mid, move_name=move[mid]['name'], animation=move[mid]['animation']))
    equipped = [o for o in objects if o['animation_class'] and o['interactive']]
    tables['weapon_objects'] = [o.copy() for o in equipped]
    require(len(room_rows) == 14 and len(placements) == 306 and len(occurrence) == 143
            and len(equipped) == 60 and sum(o['placements'] > 0 for o in equipped) == 52
            and sum(o['placements'] for o in equipped) == 99 and len(dispatch) == 52, 'Object count')
    if fluff is not None:
        # Short search terms verified against the original hints, not copied
        # full hint strings. No speculative object ID or save bit is assigned.
        hints = [
            (0x3408, b'SINK', 'Sink', 'Environmental clue'),
            (0x3434, b'BRIEFCASE', 'Briefcase', 'Weapon hint'),
            (0x345c, b'CHAIRMAN', 'Chair', 'Weapon hint (wordplay)'),
            (0x34a0, b'FIRE', 'Fire', 'Environmental hazard'),
            (0x34d4, b'T.V.', 'Television', 'Weapon hint'),
            (0x3564, b'TABLES', 'Table', 'Breakable object hint'),
            (0x3940, b'FORKLIFT', 'Forklift', 'Arena tagline'),
            (0x4584, b'WEAPON DIVERSITY', 'Weapon diversity', 'Statistics label'),
            (0x7008, b'NEW WEAPON USED', 'New weapon used', 'Statistics message'),
        ]
        names = tables['weapon_name_evidence'] = []
        for offset, needle, name, context in hints:
            end = fluff.index(b'\0', offset)
            require(needle in fluff[offset:end], f'FLUFF hint {offset:#x}')
            names.append(dict(name=name, context=context, source='FLUFF.OVR',
                              source_offset=f'0x{offset:04X}', source_address=f'0x{BASE+offset:08X}',
                              object_id=None, save_offset=None))
    expected = {1: (113, 124), 2: (137, 147), 3: (125, 136)}
    for row in dispatch:
        fam = row['animation_class']
        if fam:
            lo, hi = expected[fam]
            # Class 2 wall pickup explicitly uses the Box clip 127.
            require(lo <= row['move_id'] <= hi or (fam == 2 and row['move_id'] == 127),
                    'Unexpected animation family')
