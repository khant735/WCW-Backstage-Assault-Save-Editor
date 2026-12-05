"""Exercise the actual inventory scanner without launching the GUI or shipping assets."""
import argparse
import ast
import hashlib
from pathlib import Path
import struct


def load_scanner(source):
    tree=ast.parse(source)
    definitions={n.name:n for n in tree.body if isinstance(n,ast.FunctionDef)}
    inventories=[n for n in ast.walk(tree)
                 if isinstance(n,ast.FunctionDef) and n.name=='model_inventory']
    assert len(inventories)==1
    scan=next(n for n in inventories[0].body
              if isinstance(n,ast.FunctionDef) and n.name=='scan')
    module=ast.Module(body=[definitions['decode_refpack'],definitions['big_entries'],scan],
                      type_ignores=[])
    ns={'hashlib':hashlib,'rows':[]}
    exec(compile(module,'<inventory scanner>','exec'),ns)
    return ns


def big(entries):
    end=16+sum(9+len(n) for n,_ in entries)
    directory=bytearray()
    payload=bytearray()
    for name,data in entries:
        directory.extend(struct.pack('>II',end+len(payload),len(data))+name+b'\0')
        payload.extend(data)
    return b'BIGF'+struct.pack('>III',end+len(payload),len(entries),end)+directory+payload


def check(source,archive=None):
    ns=load_scanner(source)
    fixture=big([(b'costu000.big',big([(b'part.pup',b'one'),(b'part.pup',b'two')]))])
    ns['scan']('fixture','fixture',fixture,0)
    assert len(ns['rows'])==4
    assert [r[1] for r in ns['rows']][-2:]==[
        'fixture/costu000.big/part.pup','fixture/costu000.big/part.pup#2']
    assert not any(r[8] for r in ns['rows'])
    print('PASS: duplicate-name synthetic archive keeps both entries and unique paths')
    if archive is not None:
        ns['rows'].clear()
        ns['scan']('COSTUMES.BIG','COSTUMES.BIG',archive,0)
        rows=ns['rows']
        assert len(rows)==4498 and len({r[1] for r in rows})==4498
        assert sum('.pup' in r[1] for r in rows)==4241
        assert not any(r[8] for r in rows)
        print('PASS: supplied COSTUMES.BIG: 4498 rows, 4241 PUPs, zero errors')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source',type=Path,default=Path(__file__).resolve().parents[1]/'src/WCWSaveEditor.py')
    p.add_argument('--archive',type=Path)
    args=p.parse_args()
    check(args.source.read_text(encoding='utf-8'),args.archive.read_bytes() if args.archive else None)
