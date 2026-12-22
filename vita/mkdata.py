"""The disc's files, out of the ISO and into a folder the Vita reads: python3 vita/mkdata.py ISO.iso OUT [ux0data].

The disc is Xbox ISO9660: the volume descriptor is a stub (authoring did that), so the root directory is found by
looking for it, and the tree walked from there. Records are (sector, size, flags, name) with odd padding between
them, so the parser resyncs on the next plausible record instead of trusting lengths.

Names keep the case the disc has them; the Vita's file layer finds them whatever the case (host/posix/kernel.cpp's
InFolder), so nothing is renamed.

With ux0data, the tree is also copied where a running Vita (or Vita3K) looks: ux0data/jet2.
"""
import struct
import sys
from pathlib import Path

SECTOR = 2048


class Disc:
    def __init__(self, path):
        self.f = open(path, 'rb')
        self.f.seek(0, 2)
        self.size = self.f.tell()

    def read(self, offset, length):
        self.f.seek(offset)
        return self.f.read(length)

    def find_root(self):
        """The root directory's byte offset: one whose first record is a directory named Media, or whose first
        two records are default.xbe and Media (what this disc has)."""
        for start in range(0x8000, min(self.size, 0x400000), SECTOR):
            d = self.read(start, SECTOR)
            for off in range(0, 8):
                names = [n for n, _, _, _ in self.directory_bytes(d[off:], SECTOR - off)]
                if 'Media' in names:
                    return start + off
        raise SystemExit('no root directory found in the first megabytes: is this an Xbox ISO9660 disc?')

    def plausible(self, d, i):
        """Is there a record at d[i]: sector and size that fit the disc, known flags, a printable short name."""
        if i + 10 > len(d):
            return None
        lba, size = struct.unpack_from('<II', d, i)
        flags, nlen = d[i + 8], d[i + 9]
        if flags not in (0x10, 0x20) or not 1 <= nlen <= 42 or i + 10 + nlen > len(d):
            return None
        name = d[i + 10:i + 10 + nlen]
        if not all(32 <= c < 127 for c in name):
            return None
        if lba * SECTOR + max(size, SECTOR) > self.size:
            return None
        return name.decode('latin1').split(';')[0], lba, size, flags & 0x10

    def directory_bytes(self, d, valid):
        """The entries in one directory's bytes: (name, lba, size, isDir). Records are followed by padding of
        unknown length, so each next one is found by scanning forward for the first plausible record."""
        out, i = [], 0
        while i < valid:
            rec = self.plausible(d, i)
            if not rec:
                i += 1
                continue
            name, lba, size, is_dir = rec
            if name not in ('.', '..'):
                out.append((name, lba, size, is_dir))
            i += 10 + len(name)
            limit = min(valid, i + 8)
            while i < limit and not self.plausible(d, i):
                i += 1
        return out

    def directory(self, at, size):
        """The entries of the directory whose bytes start at the byte offset `at`."""
        return self.directory_bytes(self.read(at, max(size, SECTOR)), max(size, SECTOR))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    disc = Disc(sys.argv[1])
    out = Path(sys.argv[2])
    root = disc.find_root()
    print(f'{sys.argv[1]}: root directory at 0x{root:x}')

    count, bytes_out = 0, 0
    todo = [('', root, 0)]
    while todo:
        path, lba, size = todo.pop()
        here = out / path if path else out
        here.mkdir(parents=True, exist_ok=True)
        for name, child, size, is_dir in disc.directory(lba, size):
            if '/' in name or name in ('.', '..', ''):
                continue
            if is_dir:
                todo.append((f'{path}/{name}' if path else name, child * SECTOR, size))
            else:
                with open(here / name, 'wb') as w:
                    left = size
                    at = child * SECTOR
                    while left > 0:
                        block = disc.read(at, min(left, 1 << 20))
                        if not block:
                            break
                        w.write(block)
                        at += len(block)
                        left -= len(block)
                count += 1
                bytes_out += size
                if count % 200 == 0:
                    print(f'  {count} files, {bytes_out >> 20} MB', end='\r')
    print(f'\n{count} files, {bytes_out >> 20} MB out to {out}')

    if len(sys.argv) > 3:   # ready where a running Vita looks: ux0data/jet2
        dest = Path(sys.argv[3]) / 'jet2'
        dest.mkdir(parents=True, exist_ok=True)
        import shutil
        for f in out.rglob('*'):
            if f.is_file():
                to = dest / f.relative_to(out)
                to.parent.mkdir(parents=True, exist_ok=True)
                if not to.exists() or to.stat().st_size != f.stat().st_size:
                    shutil.copy2(f, to)
        print(f'copied to {dest}')


if __name__ == '__main__':
    main()
