"""Regression checks for the generated USA SQLite database, including minimal builds."""
import sqlite3
import sys
from pathlib import Path


def check(path):
    db=sqlite3.connect(path.resolve().as_uri()+'?mode=ro',uri=True)

    def expect(sql, rows):
        result=db.execute(sql).fetchall()
        if result!=rows:
            raise AssertionError((sql,result,rows))

    expect('PRAGMA integrity_check',[('ok',)])
    expect('SELECT count(*), count(DISTINCT roster_index), count(*)-count(roster_index) FROM mayhem_comparison',
           [(56,28,27)])
    expect('SELECT count(*),min(internal_id),max(internal_id),count(DISTINCT internal_id) FROM roster',
           [(64,0,63,64)])
    expect("SELECT wrestler,internal_id,preset_count FROM identity_leads WHERE clue='CHAVO TRUNKS'",
           [('LT. LOCO',57,0)])
    expect("SELECT slot FROM persona_outfits WHERE persona='SURFER STING' ORDER BY slot",[(2,),(3,)])
    expect("SELECT count(*) FROM historical_outfits WHERE search_name='Chris Benoit'",[(0,)])
    expect("SELECT count(DISTINCT payload_sha256),count(*) FROM lead_clips WHERE clue='BENOIA'",[(1,4)])
    expect("SELECT count(*) FROM move_inventory WHERE name LIKE 'TAUNT%' AND default_users=''",[(16,)])
    expect('SELECT count(*),sum(copies) FROM payload_groups',[(574,4756)])
    expect('SELECT move_id,same_payload_other_ids FROM unlisted_clips ORDER BY move_id',
           [(557,'555'),(558,'556 | 559'),(559,'556 | 558')])
    expect("SELECT count(*) FROM roster_audit WHERE status<>'Verified'",[(0,)])
    expect('SELECT count(*) FROM assigned_moves WHERE ordinal IS NULL',[(0,)])
    if db.execute("SELECT 1 FROM sqlite_master WHERE name='caw_texture_users'").fetchone():
        expect("SELECT count(*),count(wrestler) FROM caw_texture_users WHERE candidate_selectors LIKE '%CHAVO%'",
               [(2,0)])
    expect('SELECT count(*),count(DISTINCT object_id) FROM arena_objects',[(170,170)])
    expect('SELECT count(*),count(DISTINCT arena_id) FROM arena_rooms',[(14,7)])
    expect('SELECT count(*),count(DISTINCT object_id) FROM arena_placements',[(306,143)])
    expect('SELECT count(*),count(DISTINCT model_id) FROM weapon_objects',[(60,57)])
    expect('SELECT count(*),count(DISTINCT object_id),count(DISTINCT model_id) FROM weapon_placements',
           [(99,52,50)])
    expect('SELECT animation_family,count(*),count(DISTINCT object_id) FROM weapon_placements GROUP BY animation_family ORDER BY animation_family',
           [('Bat',18,11),('Box',72,36),('Chair',9,5)])
    expect('SELECT count(*),count(DISTINCT object_id) FROM door_placements',[(30,30)])
    expect("SELECT move_id FROM weapon_animation_dispatch WHERE action='Pick up' ORDER BY animation_class",
           [(37,),(118,),(141,),(130,)])
    expect("SELECT move_id FROM weapon_animation_dispatch WHERE action='Wall pickup' ORDER BY animation_class",
           [(37,),(115,),(127,),(127,)])
    expect('SELECT count(*) FROM weapon_moves',[(780,)])
    expect('SELECT count(*) FROM weapon_name_evidence WHERE object_id IS NOT NULL OR save_offset IS NOT NULL',[(0,)])
    if db.execute("SELECT 1 FROM sqlite_master WHERE name='arena_bse_models'").fetchone():
        expect('SELECT count(*),count(DISTINCT model_id),count(base_ordinal) FROM arena_bse_models',[(363,132,151)])
        expect("SELECT count(*) FROM weapon_placements WHERE bse_ordinals IS NULL OR bse_ordinals=''",[(0,)])
    else:
        expect('SELECT count(bse_ordinals) FROM arena_placements',[(0,)])
    db.close()
    print('Verified',path)


if __name__=='__main__':
    for name in sys.argv[1:] or ['output/WCW_Unlocks.sqlite']:
        check(Path(name))
