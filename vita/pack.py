#!/usr/bin/env python3
"""The disc's Media folder made small, for the memory card: python3 vita/pack.py MEDIA OUT

MEDIA is the disc's folder (vita/mkdata.py, or a copy of the disc), OUT a new one with the files that became smaller, to
be copied over those in ux0:data/jet2/Media.
Entering a mission reads some 20 MB, and a card gives about 13 MB a second; most of the files are a fifth to two fifths
of their size when packed, and unpacked much faster than read (vita/src/squeeze.h). The names stay, and the game
takes a file either way, so the two can be mixed. MEDIA is only read, and every packed file is unpacked and compared with the disc's before it is written."""
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

if len(sys.argv) != 3:
    raise SystemExit(__doc__)
media, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
if not (media / 'Stage').is_dir():
    raise SystemExit(f'{media} is not the disc\'s Media folder: there is no Stage in it')
if out == media or media in out.parents or out in media.parents:
    raise SystemExit('OUT has to be a folder apart from MEDIA')
tool, source = HERE / 'build/pack', HERE / 'pack.cpp'
if not tool.exists() or tool.stat().st_mtime < max(f.stat().st_mtime for f in (source, HERE / 'src/squeeze.h')):
    tool.parent.mkdir(exist_ok=True)
    subprocess.run(['clang++', '-O2', '-std=c++20', '-o', tool, source, '-pthread'], check=True)
raise SystemExit(subprocess.run([tool, media, out]).returncode)
