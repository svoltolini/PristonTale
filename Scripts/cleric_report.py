"""Read packaged tour logs without changing game files. No external dependencies."""
import math
import re
import statistics as stats
import struct
import sys
from pathlib import Path

folder=Path(sys.argv[1])
for log in sorted(folder.glob('*.log')):
    data=log.read_text(errors='replace')
    passed=re.findall(r'PristonTour PASS ([0-9]+x[0-9]+) (.+)',data)
    print(log.stem,passed[-1] if passed else 'incomplete or failed')
    for line in re.findall(r'BELL_SUSTAIN .+',data):
        print('   ',line)
    for png in sorted((folder/log.stem).glob('*.png')):
        with png.open('rb') as f:
            w,h=struct.unpack('>II',f.read(24)[16:])
        if passed and f'{w}x{h}'!=passed[-1][0]: print('   size mismatch',png,w,h)
    if 'bench' not in log.stem: continue
    samples={'solo':[],'pack':[]}
    for match in re.finditer(r'PLAYER_COST 1 (\d+) 3 ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+)', data):
        stage=int(match[1])
        if stage==2 or 5<=stage<=10:
            samples['solo' if stage==2 else 'pack'].append([float(v) for v in match.groups()[1:]])
    for area,rows in samples.items():
        rows=rows[10:]
        print('   ',area,len(rows),'frames after warm-up, median / p95 / peak ms')
        for label,col in zip(['wall','game','render','GPU'],zip(*rows)):
            print('     ',label,round(stats.median(col),3),sorted(col)[math.ceil(.95*len(col))-1],max(col))
