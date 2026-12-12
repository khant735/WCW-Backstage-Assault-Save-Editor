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
    db.close()
    print('Verified',path)


if __name__=='__main__':
    for name in sys.argv[1:] or ['output/WCW_Unlocks.sqlite']:
        check(Path(name))
