"""Print a generic PS1 RAM polygon-link summary, without exporting assets."""
import argparse
from collections import Counter
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'src'))
from psx_gpu_diagnostics import scan_packets, direct_links

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('ram', nargs='+', type=Path)
    args = parser.parse_args()
    for file in args.ram:
        packets = scan_packets(file.read_bytes())
        links = direct_links(packets)
        print(f'{file.name}: {len(packets)} candidates, {len(links)} direct links')
        print('page  VRAM origin  CLUT origin  count')
        for (page, origin, clut), count in sorted(Counter(
                (p.page_key,p.page_origin,p.clut_origin) for p,_ in links).items()):
            print(f'{page:#05x} {str(origin):>14} {str(clut):>14} {count:6}')

if __name__ == '__main__':
    main()
