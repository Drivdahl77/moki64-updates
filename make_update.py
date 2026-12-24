#!/usr/bin/env python3
"""Makes the files for the MOKI 64 update page (0.66.88).

  python3 scripts/make_update.py VERSION KERNEL_ELF|- OUT_DIR [needs=VERSION] [NAME.APP=path/to/app.elf ...]

KERNEL_ELF may be - for an update of programs only. needs=VERSION is the oldest kernel the programs work with.

OUT_DIR gets: latest.txt (the list MOKI reads), the kernel cut into pieces of at most 3 MB, and one file per
program. Everything goes to the GitHub page together; latest.txt goes LAST so MOKI never sees a list whose
files are not there yet. Piece names carry the version so an old download can never be mixed with a new one."""
import os, sys, zlib
PIECE = 3 * 1000 * 1000
MARK = b'MOKI64 PROGRAM 2'   # from 0.83.0 MOKI only runs its own programs from C:\\APPS when they end with this (kernel/userland.inc)

def crc(b): return zlib.crc32(b) & 0xffffffff

def main(argv):
    if len(argv) < 4: sys.exit(__doc__)
    version, kernel, out = argv[1], argv[2], argv[3]
    parts = version.split('.')
    if len(parts) != 3 or not all(p.isdigit() and int(p) < 1000 for p in parts): sys.exit('bad version')
    os.makedirs(out, exist_ok=True)
    lines = [version]
    if kernel != '-':
        data = open(kernel, 'rb').read()
        if data[:4] != b'\x7fELF': sys.exit('the kernel is not an ELF file')
        names = []
        for i in range(0, len(data), PIECE):
            n = 'k-%s.%d' % (version, i // PIECE)
            open(os.path.join(out, n), 'wb').write(data[i:i + PIECE]); names.append(n)
        lines.append('kernel %d %08x %s' % (len(data), crc(data), ' '.join(names)))
    for a in argv[4:]:
        if a.startswith('needs='):
            lines.append('needs ' + a[6:]); continue
        name, path = a.split('=', 1)
        b = open(path, 'rb').read()
        if b[:4] != b'\x7fELF': sys.exit(name + ' is not an ELF file')
        if not b.endswith(MARK): b += MARK
        f = '%s-%s' % (name.lower().replace('.', '-'), version)
        open(os.path.join(out, f), 'wb').write(b)
        lines.append('app %s %d %08x %s' % (name, len(b), crc(b), f))
    open(os.path.join(out, 'latest.txt'), 'w').write('\n'.join(lines) + '\n')
    print('\n'.join(lines))

if __name__ == '__main__': main(sys.argv)
