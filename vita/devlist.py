#!/usr/bin/env python3
"""Makes src/JSRF/Menu/DevMenuList.hpp, what the test builds' menu (DevMenu.cpp) offers: the missions of every stage and the
mission each cutscene is played by, as the disc's mission files have them.

  python3 vita/devlist.py [game-data/Media]
"""
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PLAYEVENT, COMMAND = 227, 0x54
LISTS = (0x18C, 0x174)   # the commands that wait for their moment, and those of the mission's start (CMission.hpp)


def main():
    media = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game-data/Media'
    stages, scenes = {}, {}
    for file in sorted((media / 'Mission').glob('*.bin')):
        name = re.fullmatch(r'mssn(\d{4})\.bin', file.name, re.I)
        if not name:
            continue
        mission, data = int(name[1]), file.read_bytes()
        stage, = struct.unpack_from('<I', data)
        # (0,0 are the Garage and the menus between missions; 34nn are the tutorials')
        if stage or mission % 100 < 94 and mission < 1000:
            if mission > 100:
                stages.setdefault(stage, []).append(mission)
        for at in LISTS:
            first, count = struct.unpack_from('<2I', data, at)
            for i in range(count):
                code, scene = struct.unpack_from('<2I', data, first + i * COMMAND + 16)
                if code == PLAYEVENT:
                    scenes.setdefault(scene, (mission, stage))
    lines = ['// Made by vita/devlist.py of the disc\'s mission files: the test builds\' menu (DevMenu.cpp)', '#pragma once',
             'struct DevStage { unsigned stage; const short * missions; int count; };',
             'struct DevScene { short event, mission; unsigned stage; };']
    for stage, missions in sorted(stages.items()):
        # the free roam of the last chapter first, then the story's from its start, then the versus game's and test runs'
        missions.sort(key=lambda m: (m // 100 != 9 or m % 5 != 0, m))
        lines.append(f'static const short s_missions{stage:x}[] = {{ {", ".join(map(str, missions))} }};')
    lines.append('static const DevStage s_stages[] = {')
    lines += [f'\t{{ 0x{stage:x}, s_missions{stage:x}, {len(missions)} }},' for stage, missions in sorted(stages.items())]
    lines += ['};', 'static const DevScene s_scenes[] = {']
    lines += [f'\t{{ {scene}, {mission}, 0x{stage:x} }},' for scene, (mission, stage) in sorted(scenes.items())]
    lines.append('};')
    (ROOT / 'src/JSRF/Menu/DevMenuList.hpp').write_text('\n'.join(lines) + '\n')
    print(f'{len(stages)} stages, {len(scenes)} cutscenes')


if __name__ == '__main__':
    main()
