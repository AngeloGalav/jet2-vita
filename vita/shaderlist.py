#!/usr/bin/env python3
"""Makes vita/shaders.list, the shaders the game compiles at its first start (vita/src/shader_list.h), of what test builds
recorded: with JSRF_RECORDSHADERS=1 in ux0:data/jet2/env.txt a build that is not a release adds every pair it draws with to
ux0:data/jet2/shaders.rec.

  python3 vita/shaderlist.py FILE.rec ...          the list of these and of what the list has already
  python3 vita/shaderlist.py --fresh FILE.rec ...  of these alone: after a change to how the shaders are written
"""
import argparse
import struct
from pathlib import Path

LIST = Path(__file__).resolve().parent / 'shaders.list'


def read_record(data):
    """The pairs of a record: each "PAIR", the two lengths and the two texts. The last may have been cut short."""
    at, pairs = 0, []
    while at + 12 <= len(data):
        mark, vertex, pixel = struct.unpack_from('<4sII', data, at)
        if mark != b'PAIR':
            raise SystemExit(f'not a record at {at}')
        at += 12
        if at + vertex + pixel > len(data):
            break
        pairs.append((data[at:at + vertex], data[at + vertex:at + vertex + pixel]))
        at += vertex + pixel
    return pairs


def read_list(data):
    mark, count, pairs = struct.unpack_from('<4sII', data)
    assert mark == b'JSL1'
    at, texts = 12, []
    for _ in range(count):
        length, = struct.unpack_from('<I', data, at)
        texts.append(data[at + 4:at + 4 + length])
        at += 4 + length
    return [tuple(texts[i] for i in struct.unpack_from('<2I', data, at + 8 * n)) for n in range(pairs)]


def write_list(pairs):
    numbers = {}
    for pair in pairs:
        for text in pair:
            numbers.setdefault(text, len(numbers))
    return (struct.pack('<4sII', b'JSL1', len(numbers), len(pairs)) + b''.join(struct.pack('<I', len(t)) + t for t in numbers) +
            b''.join(struct.pack('<2I', numbers[v], numbers[p]) for v, p in pairs))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--fresh', action='store_true')
    ap.add_argument('records', nargs='+', type=Path)
    a = ap.parse_args()
    had = read_list(LIST.read_bytes()) if LIST.exists() and not a.fresh else []
    pairs = dict.fromkeys(had)
    for record in a.records:
        found = read_record(record.read_bytes())
        print(f'{record}: {len(found)} pairs, {len(set(found) - pairs.keys())} of them new')
        pairs.update(dict.fromkeys(found))
    LIST.write_bytes(write_list(list(pairs)))
    print(f'{LIST.name}: {len(pairs)} pairs, {len({t for p in pairs for t in p})} shaders, {LIST.stat().st_size >> 10} KB')


if __name__ == '__main__':
    main()
