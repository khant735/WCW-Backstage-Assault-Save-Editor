"""Read-only LICENSEA.DAT sector-template classification; no license/logo export."""
import argparse
from hashlib import sha256
from pathlib import Path
import struct

SECTOR=2336
USER=2048
LOGO_EXTENT=0x3278

def audit(blob):
    assert len(blob)==12*SECTOR
    digest=sha256(blob).hexdigest()
    assert digest=='492b094e1f8764a08a939c9a5f52bb14477eab7d24c17240bbb8eebfe772725c'
    payloads=[]
    for i in range(12):
        rec=memoryview(blob)[i*SECTOR:(i+1)*SECTOR]
        a,b=struct.unpack_from('<II',rec)
        assert a==b==0x00080000
        assert not any(rec[8+USER:])
        payloads.append(bytes(rec[8:8+USER]))
    assert all(not any(p) for p in payloads[:4])
    text=payloads[4].rstrip(b'\0')
    assert len(text)==70 and all(32<=b<=126 for b in text)
    assert b'Licensed' in text and b'Sony' in text
    logo=b''.join(payloads[5:])
    assert len(logo)==7*USER
    assert struct.unpack_from('<3I',logo)==(0x41,0,1)
    assert len(logo[LOGO_EXTENT:])==1416 and all(x==255 for x in logo[LOGO_EXTENT:])
    print('Original SHA-256:',digest)
    print('Records:',12,'record bytes:',SECTOR,'duplicated subheader bytes per record:',8)
    print('User-area bytes:',12*USER,'zero checksum/ECC template bytes:',12*(SECTOR-8-USER))
    print('Zero user areas:',4,'notice bytes:',len(text),'notice zero padding:',USER-len(text))
    print('Platform logo payload bytes:',LOGO_EXTENT,'FF padding bytes:',len(logo)-LOGO_EXTENT)
    print('PASS: structural sector-template classification; proprietary logo not decoded or reconstructed')

if __name__=='__main__':
    if not __debug__:raise RuntimeError('Run without -O')
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('file',type=Path)
    args=p.parse_args()
    audit(args.file.read_bytes())
