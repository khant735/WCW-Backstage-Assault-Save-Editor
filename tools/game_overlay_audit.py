"""Read-only identity and mapped-layout audit of a raw GAME.OVR image."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct
from caw_portable_audit import refpack

EXPECTED_SHA='7b934b6e2f7b92691879c7f46e6a8b5ef1f3633ca871c28b35ace0820a243d25'

def base_candidates(blob):
    # A bounded code-likely prefix, not a fully established code boundary.
    words=struct.unpack_from(f'<{0x38000//4}I',blob)
    prologues={i*4 for i,w in enumerate(words) if w>>16==0x27bd and w&0x8000}
    targets={0x80000000|((w&0x03ffffff)<<2) for w in words if w>>26==3}
    targets={t for t in targets if 0x800b0000<=t<0x80100000}
    bases=Counter(t-o for t in targets for o in prologues if 0x800a0000<=t-o<0x800c0000)
    return bases,len(targets),len(prologues)

def audit(blob):
    assert len(blob)==403052 and len(blob)%4==0
    digest=sha256(blob).hexdigest()
    assert digest==EXPECTED_SHA
    assert all(blob.find(m)<0 for m in (b'PS-X EXE',b'BIGF',b'SHPP'))
    assert len(blob)-len(blob.rstrip(b'\0'))==125975
    bases,targets,prologues=base_candidates(blob)
    (base,score),(runner,runner_score)=bases.most_common(2)
    assert (base,score,runner_score)==(0x800b1b20,359,33)
    header=struct.unpack_from('<7I',blob)
    assert header[0]==6 and header[-1]==0
    assert all(base<=v<base+len(blob) and v%4==0 for v in header[1:-1])
    table2=struct.unpack_from('<7I',blob,28)
    assert all(base<=v<base+len(blob) and v%4==0 for v in table2)
    candidates=[]
    off=-1
    while (off:=blob.find(b'\x10\xfb',off+1))>=0:
        try:
            refpack(blob[off:])
        except ValueError:
            candidates.append(off)
        else:
            raise AssertionError(f'Unexpected successful RefPack candidate at {off:#x}')
    assert candidates==[0x14f3,0x5678,0xe45f]
    print('Original SHA-256:',digest)
    print('Raw little-endian words:',len(blob)//4)
    print('Trailing zero bytes:',len(blob)-len(blob.rstrip(b'\0')))
    print('Static mapping candidate:',hex(base),'exclusive end:',hex(base+len(blob)))
    print('Distinct candidate call targets:',targets,'prologue signatures:',prologues)
    print('Best matching base score:',score,'runner-up:',hex(runner),runner_score)
    print('Initial bounded address tables: 5 + 7 pointers; semantics not assigned')
    print('RefPack-like signatures rejected:',len(candidates))
    print('PASS: identity and bounded static layout; no full instruction round trip or runtime equivalence claim')

if __name__=='__main__':
    if not __debug__:raise RuntimeError('Run without -O')
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('overlay',type=Path)
    args=p.parse_args()
    audit(args.overlay.read_bytes())
