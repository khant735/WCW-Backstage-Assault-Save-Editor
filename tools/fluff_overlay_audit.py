"""Read-only FLUFF.OVR layout and existing research cross-check (not a recompiler)."""
import argparse
import csv
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct

BASE = 0x800b1b20
SIZE = 400552
EXPECTED_SHA = 'cd6406052aab017f1d5ee3b3b980809d8c2a56f71f5e39b095cd22a4c2d434fd'

def word(blob, address):
    offset=address-BASE
    assert offset%4==0 and 0<=offset<=len(blob)-4
    return struct.unpack_from('<I',blob,offset)[0]

def pointed_text(blob, address):
    target=word(blob,address)-BASE
    assert 0<=target<len(blob)
    return blob[target:blob.index(0,target)].decode('latin1')

def read_csv(path):
    with path.open(newline='',encoding='utf-8-sig') as f:
        return list(csv.DictReader(f))

def check_research(blob, resources):
    groups=read_csv(resources/'menu_groups.csv')
    choices=read_csv(resources/'menu_choices.csv')
    costumes=read_csv(resources/'WCW_costume_unlock_table.csv')
    assert len(groups)==39 and len(choices)==1016 and len(costumes)==19
    for row in groups:
        assert pointed_text(blob,int(row['pointer_address'],16))==row['label']
    for row in choices:
        assert pointed_text(blob,int(row['pointer_address'],16))==row['text']
    counts=Counter(int(row['candidate_group']) for row in choices)
    for row in groups:
        assert counts[int(row['candidate_group'])]==int(row['menu_entries'])
    table=blob[0x5cfe4:0x5cfe4+40]
    pairs=list(struct.iter_unpack('BB',table[:-2]))
    assert table[-2:]==b'\xff\xff'
    assert pairs==[(int(r['wrestler_id']),int(r['costume_id'])) for r in costumes]
    print('Existing Save Editor CSV checks: 39 headings, 1016 choices, 19 pairs exact')

def audit(blob,resources=None):
    assert len(blob)==SIZE and len(blob)%4==0
    digest=sha256(blob).hexdigest()
    assert digest==EXPECTED_SHA
    # This is a raw mapped overlay, not an archive or self-contained PS-X EXE.
    assert blob[:4]==struct.pack('<I',5)
    assert all(blob.find(m)<0 for m in (b'PS-X EXE',b'BIGF',b'SHPP'))
    assert len(blob)-len(blob.rstrip(b'\0'))==12751
    # Confirm only the already documented address relationship, not its semantics.
    call_address=0x800c6acc
    instruction=word(blob,call_address)
    assert instruction>>26==3
    target=((call_address+4)&0xf0000000)|((instruction&0x03ffffff)<<2)
    assert target==0x800df38c
    assert word(blob,0x800c6ad8)>>26==5  # BNE
    assert word(blob,0x800eceac)>>26==0x24  # LBU
    assert word(blob,0x800eceb4)>>26==0x24
    assert word(blob,0x800ecee4)>>26==0x24
    assert word(blob,0x800ecef4)>>26==0x24
    order=blob[0x5e328:0x5e350]
    assert len(order)==40 and len(set(order))==40
    assert set(order)==set(range(41))-{37}
    print('Original SHA-256:',digest)
    print('Mapped address range:',hex(BASE),hex(BASE+SIZE),'(exclusive)')
    print('Raw little-endian words:',len(blob)//4)
    print('Trailing zero bytes:',len(blob)-len(blob.rstrip(b'\0')))
    print('Documented native address relationship and table bounds verified')
    if resources is not None:
        check_research(blob,resources)
    else:
        print('Optional current Save Editor CSV cross-check not requested')
    print('PASS: source identity, bounded structural checks and selected existing research; not semantic instruction/overlay round trip')

if __name__=='__main__':
    if not __debug__: raise RuntimeError('Run without -O')
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('overlay',type=Path)
    parser.add_argument('--editor-resources',type=Path)
    args=parser.parse_args()
    audit(args.overlay.read_bytes(),args.editor_resources)
