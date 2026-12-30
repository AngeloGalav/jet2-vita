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
        """Find an XDVDFS volume or fall back to the original ISO9660-style Xbox layout."""
        magic = b'MICROSOFT*XBOX*MEDIA'
        bases = (0, 0x18300000, 0x0FD90000, 0x02080000)
        for base in bases:
            volume_offset = base + 32 * SECTOR
            if volume_offset + SECTOR > self.size:
                continue
            volume = self.read(volume_offset, SECTOR)
            if len(volume) == SECTOR and volume[:20] == magic and volume[-20:] == magic:
                sector, size = struct.unpack_from('<II', volume, 20)
                return 'xdvdfs', base, sector, size

        for start in range(0x8000, min(self.size, 0x400000), SECTOR):
            d = self.read(start, SECTOR)
            for off in range(0, 8):
                names = [n for n, _, _, _ in self.directory_bytes(d[off:], SECTOR - off)]
                if 'Media' in names:
                    return 'iso9660', 0, start + off, 0
        raise SystemExit('no Xbox XDVDFS or ISO9660 root directory found: is this an Xbox disc image?')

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

    def xdvdfs_directory(self, base, sector, size):
        """Walk an XDVDFS binary directory table at base + sector * 2048."""
        if not size:
            return []
        table = self.read(base + sector * SECTOR, size)
        if len(table) < 14:
            return []
        if table[:2] == b'\xff\xff':
            return []

        out = []
        pending = [0]
        seen = set()
        while pending:
            at = pending.pop()
            if at in seen or at + 14 > len(table):
                continue
            seen.add(at)
            left, right = struct.unpack_from('<HH', table, at)
            child, child_size = struct.unpack_from('<II', table, at + 4)
            attributes, name_len = table[at + 12], table[at + 13]
            if not name_len or at + 14 + name_len > len(table):
                continue
            name = table[at + 14:at + 14 + name_len].decode('ascii', 'replace')
            if name not in ('.', '..'):
                out.append((name, child, child_size, bool(attributes & 0x10)))
            if left:
                pending.append(left * 4)
            if right:
                pending.append(right * 4)
        return out


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    disc = Disc(sys.argv[1])
    out = Path(sys.argv[2])
    kind, base, root_sector, root_size = disc.find_root()
    root_offset = base + root_sector * SECTOR if kind == 'xdvdfs' else root_sector
    print(f'{sys.argv[1]}: {kind} root at 0x{root_offset:x}')

    count, bytes_out = 0, 0
    todo = [('', base, root_sector, root_size)]
    while todo:
        path, part_base, sector, size = todo.pop()
        here = out / path if path else out
        here.mkdir(parents=True, exist_ok=True)
        entries = disc.xdvdfs_directory(part_base, sector, size) if kind == 'xdvdfs' else disc.directory(sector, size)
        for name, child, child_size, is_dir in entries:
            if '/' in name or name in ('.', '..', ''):
                continue
            if is_dir:
                next_sector = child if kind == 'xdvdfs' else child * SECTOR
                todo.append((f'{path}/{name}' if path else name, part_base, next_sector, child_size))
            else:
                with open(here / name, 'wb') as w:
                    left = child_size
                    at = part_base + child * SECTOR if kind == 'xdvdfs' else child * SECTOR
                    while left > 0:
                        block = disc.read(at, min(left, 1 << 20))
                        if not block:
                            break
                        w.write(block)
                        at += len(block)
                        left -= len(block)
                count += 1
                bytes_out += child_size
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
