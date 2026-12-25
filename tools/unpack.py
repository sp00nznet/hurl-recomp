#!/usr/bin/env python3
"""unpack.py CD [GAMEDIR]: lay out your H.U.R.L. CD (Deep River Publishing, 1995).

CD is an image (.iso, or a .cue with its .bin), a .zip that holds one, whatever it is called in there, or the
drive or a folder with the disc's files. GAMEDIR/HURL gets the files of the disc's root, what the game reads as
it runs. The other folders (another game, the sound setup's art) stay on the disc.
"""
import io
import os
import re
import sys
import zipfile

_PC = os.environ.get('PCRECOMP') or os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'pcrecomp')
sys.path.insert(0, os.path.join(_PC, 'tools', 'assets'))
from iso_peek import walk                                   # noqa: E402

NEEDED = ['H.EXE', 'KIT.OVL', 'FAT.OPL', 'GRAPH.RES', 'GRAPH.TAB', 'INTRO.RES', 'MLOGO.FLI', 'LEV1.DTF', '1.XMI', 'BALTHROW.SND']


class Image:
    """What iso_peek reads from: an open image with 2048-byte sectors, or a raw BIN's 2352 (mode 1, or mode 2 form 1)."""

    def __init__(self, fh):
        self.fh = fh
        head = fh.read(16)
        self.raw = head[:12] == b'\0' + b'\xff' * 10 + b'\0'
        self.head = 24 if self.raw and head[15] == 2 else 16

    def read(self, off, size):
        if not self.raw:
            self.fh.seek(off)
            return self.fh.read(size)
        first, last = off // 2048, (off + size + 2047) // 2048
        self.fh.seek(first * 2352)
        raw = self.fh.read((last - first) * 2352)
        data = b''.join(raw[i + self.head:i + self.head + 2048] for i in range(0, len(raw), 2352))
        return data[off - first * 2048:][:size]


def in_zip(path):
    """The image in a zip: the first member with an ISO9660 volume in it (its name may have no extension)."""
    z = zipfile.ZipFile(path)
    for i in sorted(z.infolist(), key=lambda i: -i.file_size):
        if 20 * 2048 < i.file_size < 1 << 30:
            r = Image(io.BytesIO(z.read(i)))
            if r.read(16 * 2048, 6)[1:] == b'CD001':
                return r
    sys.exit('unpack: there is no CD image in %s' % path)


def files(src):
    """{NAME: function that reads it} for the files in the disc's root."""
    if os.path.isdir(src):
        return {n.upper(): (lambda p=os.path.join(src, n): open(p, 'rb').read())
                for n in os.listdir(src) if os.path.isfile(os.path.join(src, n))}
    if src.lower().endswith('.cue'):
        m = re.search(r'FILE\s+"([^"]+)"', open(src, encoding='utf-8', errors='replace').read())
        if not m:
            sys.exit('unpack: %s names no BIN' % src)
        src = os.path.join(os.path.dirname(src), os.path.basename(m[1]))
    r = Image(open(src, 'rb'))
    if r.read(16 * 2048, 6)[1:] != b'CD001' and zipfile.is_zipfile(src):     # in this order: the disc ends in a zip's trailer
        r = in_zip(src)
    return {p.upper(): (lambda o=o, s=s: r.read(o, s)) for p, o, s in walk(r) if '/' not in p and '\\' not in p}


def main():
    src, game = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else 'game'
    have = files(src)
    missing = [n for n in NEEDED if n not in have]
    if missing:
        sys.exit('unpack: %s is not the H.U.R.L. CD (no %s)' % (src, ', '.join(missing[:4])))
    out = os.path.join(game, 'HURL')
    os.makedirs(out, exist_ok=True)
    for n, read in have.items():
        with open(os.path.join(out, n), 'wb') as f:
            f.write(read())
    print('%d files in %s' % (len(have), out))


if __name__ == '__main__':
    main()
