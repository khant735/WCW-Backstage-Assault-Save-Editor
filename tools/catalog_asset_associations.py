import csv, re, collections, argparse
from pathlib import Path

def main():
    p=argparse.ArgumentParser(); p.add_argument('catalog',type=Path); p.add_argument('output',type=Path); a=p.parse_args()
    with a.catalog.open(newline='',encoding='utf-8') as f: rows=list(csv.DictReader(f))
    matches=collections.defaultdict(set)
    for r in rows:
        if r['archive']=='COSTUMES.BIG': matches[r['sha256']].add(r['path'].split('/')[0])
    with a.output.open('w',newline='',encoding='utf-8') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0])+['family','selection_hex','matching_costume_archives','association_status']); w.writeheader()
        for r in rows:
            m=re.fullmatch(r'(.+)([0-9a-f]{2})\.pup',r['filename'].lower()); slots=sorted(matches[r['sha256']])
            w.writerow(dict(r,family=m[1] if m else '',selection_hex=m[2] if m else '',matching_costume_archives=';'.join(slots),association_status='exact_binary_match' if slots else 'usage_unverified'))
if __name__=='__main__': main()
