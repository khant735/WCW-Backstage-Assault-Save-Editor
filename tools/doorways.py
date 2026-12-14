"""Decode and validate the 15 physical doorway pairs for USA SLUS-01274.

Raw linked IDs are retained, not repaired. The independent destination room
and arena tables plus the spawn-coordinate rows identify the actual pairs.
"""
from collections import Counter
import struct

BASE = 0x800B1B20
NAMES = 0x800EA418
ROOMS = 0x800EA0F8
SPAWNS = 0x800EA000


def arena_order(arenas, game):
    """Bind GAME's level indices to FLUFF's menu/save lock indices by name."""
    menu_names = {r['name']: r for r in arenas}
    aliases = {'BATHROOM': 'BATHROOMS', 'LOCKER ROOM': 'LOCKER ROOMS'}
    order = {}
    for i in range(7):
        ptr = struct.unpack_from('<I', game, NAMES-BASE+4*i)[0]-BASE
        if not 0 <= ptr < len(game):
            raise ValueError('GAME arena name pointer')
        name = game[ptr:game.index(b'\0', ptr)].decode('ascii')
        menu = menu_names[aliases.get(name, name)]
        menu.update(game_arena_id=i, game_name=name, bse=f'Level{i+1}.bse')
        order[i] = menu
    if len({r['arena_id'] for r in order.values()}) != 7:
        raise ValueError('Duplicate GAME arena name')
    return order


def decode(tables, game):
    """Join the original 31-row lookup to static placements and 15 routes."""
    doors = tables['doors']
    side_ids = {d['object_id'] for d in doors if d['object_id']}
    placements = [r for r in tables['arena_placements'] if r['object_id'] in side_ids]
    source = {r['object_id']: r for r in placements}
    menu_by_game = {r['game_arena_id']: r for r in tables['arenas']}
    if len(source) != 30 or len(placements) != 30:
        raise ValueError('Door sides')
    by_id = {d['object_id']: d for d in doors if d['object_id']}
    room_keys = {(r['game_arena_id'], r['room_index']) for r in tables['arena_rooms']}

    for d in doors:
        i, oid = d['row_id'], d['object_id']
        room = game[ROOMS-BASE+i]
        spawn = struct.unpack_from('<4h', game, SPAWNS-BASE+8*i)
        side = source.get(oid)
        dest_game = (side['game_arena_id'] if d['destination_raw'] < 0
                     else d['destination_raw']) if side else None
        dest_menu = menu_by_game.get(dest_game)
        d.update(source_game_arena_id=side['game_arena_id'] if side else None,
                 source_arena_id=side['arena_id'] if side else None,
                 source_arena=side['arena'] if side else None,
                 source_room_index=side['room_index'] if side else None,
                 destination_game_arena_id=dest_game,
                 destination_arena_id=dest_menu['arena_id'] if dest_menu else None,
                 destination_room_index=room if side else None,
                 raw_room=room, cross_arena=int(d['destination_raw'] >= 0) if side else None,
                 spawn_a_x=spawn[0] if side else None, spawn_a_z=spawn[1] if side else None,
                 spawn_b_x=spawn[2] if side else None, spawn_b_z=spawn[3] if side else None,
                 paired_door_id=None, doorway_id=None, raw_link_matches=None,
                 nearest_spawn_side=None, spawn_distance_sq_x4=None)
        if side:
            if (dest_game, room) not in room_keys:
                raise ValueError(f'Invalid destination of door {oid}')
            d['destination'] = dest_menu['name']
            if d['destination_raw'] < 0:
                d['status'] = 'Same-arena room transition; no destination arena bit'

    for oid, d in by_id.items():
        src = d['source_game_arena_id'], d['source_room_index']
        dst = d['destination_game_arena_id'], d['destination_room_index']
        candidates = [other for other, r in by_id.items() if other != oid
                      and (r['source_game_arena_id'], r['source_room_index']) == dst
                      and (r['destination_game_arena_id'], r['destination_room_index']) == src]
        if len(candidates) != 1:
            raise ValueError(f'Ambiguous reverse route for {oid}: {candidates}')
        partner = candidates[0]
        # GAME 800E74F0–800E7544 uses fixed-point multiply by 8 for
        # ordinary placement coordinates. The spawn table uses the
        # wrestler-coordinate units. Double both midpoint coordinates to
        # avoid introducing floats or rounding into the ranking.
        sum_x = d['spawn_a_x'] + d['spawn_b_x']
        sum_z = d['spawn_a_z'] + d['spawn_b_z']
        distances = sorted(((sum_x-16*p['x'])**2+(sum_z-16*p['z'])**2, k)
                           for k,p in source.items()
                           if (p['game_arena_id'],p['room_index']) == dst)
        if not distances or distances[0][1] != partner or (
                len(distances)>1 and distances[0][0] == distances[1][0]):
            raise ValueError(f'Spawn nearest side disagrees with route: {oid}')
        d.update(paired_door_id=partner, raw_link_matches=int(d['linked_id']==partner),
                 nearest_spawn_side=distances[0][1], spawn_distance_sq_x4=distances[0][0])

    pairs = tables['doorways'] = []
    for oid, a in sorted(by_id.items()):
        partner = a['paired_door_id']
        b = by_id[partner]
        if b['paired_door_id'] != oid:
            raise ValueError('Nonreciprocal route')
        if oid > partner:
            continue
        key = f'{oid}-{partner}'
        a['doorway_id'] = b['doorway_id'] = key
        pairs.append(dict(doorway_id=key, side_a=oid, side_b=partner,
                          arena_a=a['source_arena'], arena_a_id=a['source_arena_id'],
                          game_arena_a_id=a['source_game_arena_id'], room_a=a['source_room_index'],
                          arena_b=b['source_arena'], arena_b_id=b['source_arena_id'],
                          game_arena_b_id=b['source_game_arena_id'], room_b=b['source_room_index'],
                          type='Between arenas' if a['cross_arena'] else 'Within arena',
                          a_to_b_runtime_mask=a['runtime_mask'], b_to_a_runtime_mask=b['runtime_mask'],
                          raw_link_a=a['linked_id'], raw_link_b=b['linked_id'],
                          raw_link_a_matches=a['raw_link_matches'], raw_link_b_matches=b['raw_link_matches'],
                          evidence='Unique reverse room route; both spawn midpoints nearest matching side'))
    if len(pairs)!=15 or Counter(p['type'] for p in pairs)!=Counter({'Between arenas':8,'Within arena':7}):
        raise ValueError('Doorway count')
    if sum(d['raw_link_matches'] for d in by_id.values()) != 23:
        raise ValueError('Unexpected original link-table discrepancies')

    for p in tables['arena_placements']:
        d = by_id.get(p['object_id'])
        p.update(doorway_id=d['doorway_id'] if d else None,
                 paired_door_id=d['paired_door_id'] if d else None)
        if d:
            p['door_destination'] = d['destination']
            p['door_status'] = d['status']
