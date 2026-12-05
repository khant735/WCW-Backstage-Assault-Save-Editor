"""Read-only EA BNKl v4 metadata inventory from a supplied MODE2/2352 disc.

Reports aggregate directory and header evidence only. Does not read samples
as audio, decode codecs, generate assets or map game events.
Reference: https://github.com/vgmstream/vgmstream/blob/master/src/meta/ea_schl.c
"""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct
from disc_metadata_audit import Image, check

def tags(data, start, bound):
    check(bytes(data[start:start+4]) == b'PT\x01\0', 'expected PSX PT header')
    p = start+4
    fields = {}
    while p < bound:
        tag=data[p];p+=1
        if tag in (0xff,0xfe):
            return fields,tag
        if tag in (0xfc,0xfd):
            continue
        check(p<bound,'missing tag length')
        n=data[p];p+=1
        # This verifier accepts the short integer patches observed in the
        # source. Extended-length patches require separate validation.
        check(n<=4 and p+n<=bound,'unsupported/truncated tag value')
        check(tag not in fields,'duplicate tag in first section')
        fields[tag]=int.from_bytes(data[p:p+n],'big');p+=n
    raise ValueError('unterminated first PT section')

def bank(data):
    check(len(data)>=20 and bytes(data[:4])==b'BNKl','BNKl header')
    version=data[4]
    slots=struct.unpack_from('<H',data,6)[0]
    header,payload,sentinel=struct.unpack_from('<III',data,8)
    check(version==4 and 20+4*slots<=header<=len(data),'version/header bounds')
    check(header+payload==len(data),'header plus payload does not match member')
    targets=[]
    for j in range(slots):
        pos=20+4*j
        delta=struct.unpack_from('<I',data,pos)[0]
        if not delta:continue
        target=pos+delta
        check(20+4*slots<=target<=header-4 and target%4==0,'PT pointer outside header')
        targets.append(target)
    targets.sort()
    check(len(targets)==len(set(targets)),'repeated PT pointer')
    rows=[]
    for i,target in enumerate(targets):
        fields,terminal=tags(data,target,targets[i+1] if i+1<len(targets) else header)
        check(0x85 in fields and 0x88 in fields,'sample count/offset metadata absent')
        check(header<=fields[0x88]<len(data),'first channel offset outside sample area')
        rows.append((fields,terminal))
    return slots,rows,sentinel

def audit(blob):
    check(blob[:4]==b'BIGF','BIGF')
    logical,count,end=struct.unpack_from('>III',blob,4)
    check(16<=end<=logical<=len(blob),'directory extent')
    p=16; markers=Counter(); banks=0;slots=0;active=0
    rates=Counter();channels=Counter();terminators=Counter();sentinels=Counter()
    codec_tags=0;loop_tags=0;sample_counts=[];field_counts=Counter()
    previous=end
    for i in range(count):
        check(p+8<end,'truncated directory')
        offset,size=struct.unpack_from('>II',blob,p)
        z=blob.find(b'\0',p+8,end)
        check(z>=0,'missing member terminator');p=z+1
        check(previous<=offset<=len(blob) and size<=len(blob)-offset,'member bounds/order')
        previous=offset+size
        data=memoryview(blob)[offset:previous]
        marker=bytes(data[:4]);markers[marker.hex()]+=1
        if marker!=b'BNKl':continue
        ns,rows,sentinel=bank(data)
        banks+=1;slots+=ns;active+=len(rows);sentinels[hex(sentinel)]+=1
        for fields,terminal in rows:
            rates[fields.get(0x84,'omitted')]+=1
            channels[fields.get(0x82,'omitted')]+=1
            terminators[hex(terminal)]+=1
            codec_tags+=bool(0x83 in fields or 0xa0 in fields)
            loop_tags+=bool(0x86 in fields or 0x87 in fields)
            sample_counts.append(fields[0x85])
            field_counts.update(fields.keys())
    check(p==end,'directory end mismatch')
    return dict(sha256=sha256(blob).hexdigest(),members=count,markers=dict(markers),
        banks=banks,declared_slots=slots,populated_slots=active,empty_slots=slots-active,
        rate_tags=dict(rates),channel_tags=dict(channels),first_section_end=dict(terminators),
        explicit_codec_headers=codec_tags,explicit_loop_headers=loop_tags,
        declared_sample_count_range=[min(sample_counts),max(sample_counts)] if active else [],
        sentinel_values=dict(sentinels),field_counts={hex(k):v for k,v in field_counts.items()})

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('image',type=Path)
    ap.add_argument('--member',default='ZSOUND.BIG')
    args=ap.parse_args()
    image=Image(args.image)
    try:
        lba,size,isdir=image.root()[args.member]
        check(not isdir,'member is a directory')
        result=audit(image.read(lba,size))
    finally:
        image.f.close()
    import json
    print(json.dumps(result,indent=2))

if __name__=='__main__':main()
