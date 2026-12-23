#!/usr/bin/env python3
"""What a log's profile (JSRF_PROFILE, JSRF_DRAWCOST: vita/src/prof_vita.cpp, gpu_vita.cpp) says, with the names of the
game's classes and functions for their addresses. Usage: profile.py LOG [ELF]"""
import bisect, os, re, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
log = Path(sys.argv[1]).read_text(errors='replace')
elf = Path(sys.argv[2]) if len(sys.argv) > 2 else HERE / 'build/console/installed/eboot.elf'
nm = Path(os.environ.get('VITASDK', Path.home() / 'vitasdk')) / 'bin/arm-vita-eabi-nm'
symbols = []
for line in subprocess.run([nm, '-nC', elf], capture_output=True, text=True).stdout.splitlines():
    at, _, name = line.split(' ', 2)
    if not at: continue   # (one that is not there)
    symbols.append((int(at, 16) & ~1, name))
places = [at for at, _ in symbols]
here = re.search(r'HostProfileFrame\(\) is at ([0-9a-f]+)', log)
moved = int(here[1], 16) - next(at for at, name in symbols if name.startswith('HostProfileFrame')) if here else 0

def name(m):
    at = (int(m[0], 16) & ~1) - moved
    i = bisect.bisect_right(places, at) - 1
    return symbols[i][1].replace('vtable for ', '') if i >= 0 and at - places[i] < 0x10000 else m[0]

rows = [re.sub(r'\b8[0-9a-f]{7}\b', name, l) for l in log.splitlines() if 'profile:' in l or 'cost:' in l]
costs = [(float(m[1]), l) for l in rows if (m := re.search(r'cost: \d+ (-?[\d.]+) ms', l))]
last = max((i for i, l in enumerate(rows) if 'is at' in l), default=0)
print('\n'.join(l for l in rows[last + 1:] if 'profile:' in l))
if costs:
    print('\nthe dearest draws of', len(costs) - 1)
    for ms, l in sorted(costs, reverse=True)[:30]: print(l)
