#!/usr/bin/env python3
"""Independent FAT32 checker (0.27.0): written apart from include/fat32_write.inc so the writer
is not checked by its own code. Exits 1 on any problem. Usage: fat32_check.py IMAGE [--list]"""
import struct, sys

def check(path, show=False):
    import mmap  # 0.29.5: read the disk in place (a 15 GB B: does not fit in memory)
    disk = open(path, 'rb')
    img = mmap.mmap(disk.fileno(), 0, access=mmap.ACCESS_READ)
    problems = []
    bpb = img[:512]
    base = 0
    if not (bpb[0] in (0xEB, 0xE9) and struct.unpack_from('<H', bpb, 11)[0] == 512):
        for i in range(4):
            p = bpb[446 + 16 * i:462 + 16 * i]
            if p[4] in (11, 12):
                base = struct.unpack_from('<I', p, 8)[0]
        bpb = img[base * 512:base * 512 + 512]
    spc = bpb[13]; reserved = struct.unpack_from('<H', bpb, 14)[0]; nfats = bpb[16]
    total = struct.unpack_from('<I', bpb, 32)[0]; fatsize = struct.unpack_from('<I', bpb, 36)[0]
    root = struct.unpack_from('<I', bpb, 44)[0]; info = struct.unpack_from('<H', bpb, 48)[0]
    data = reserved + nfats * fatsize
    clusters = (total - data) // spc
    off = lambda sector: (base + sector) * 512
    fats = [img[off(reserved + i * fatsize):off(reserved + (i + 1) * fatsize)] for i in range(nfats)]
    for i in range(1, nfats):
        if fats[i] != fats[0]:
            problems.append(f'FAT copy {i} differs from copy 0')
    fat = [v & 0x0FFFFFFF for v in struct.unpack_from(f'<{clusters + 2}I', fats[0])]
    owner = {}

    def chain(c, who):
        out = []
        while 2 <= c < clusters + 2:
            if c in owner:
                problems.append(f'cluster {c} used by both {owner[c]} and {who}')
                break
            owner[c] = who
            out.append(c)
            n = fat[c]
            if n >= 0x0FFFFFF8:
                return out
            if n == 0:
                problems.append(f'{who}: chain runs into a free cluster at {c}')
                return out
            c = n
        if c and not (2 <= c < clusters + 2) and c < 0x0FFFFFF8:
            problems.append(f'{who}: bad link {c}')
        return out

    def read_chain(cl):
        return b''.join(img[off(data + (c - 2) * spc):off(data + (c - 1) * spc)] for c in cl)

    files = {}

    def walk(dcluster, path, parent):
        raw = read_chain(chain(dcluster, path or '\\'))
        lfn = {}; lfn_sum = None; lfn_count = 0
        seen = set()
        for i in range(0, len(raw), 32):
            e = raw[i:i + 32]
            if e[0] == 0:
                break
            if e[0] == 0xE5:
                lfn = {}; continue
            if e[11] == 0x0F:
                seq = e[0] & 0x1F
                if e[0] & 0x40:
                    lfn = {}; lfn_sum = e[13]; lfn_count = seq
                chars = e[1:11] + e[14:26] + e[28:32]
                lfn[seq] = chars
                if e[13] != lfn_sum:
                    problems.append(f'{path}: long-name checksum mismatch')
                continue
            if e[11] & 0x08:
                continue
            short = e[0:8].decode('latin1').rstrip() + ('.' + e[8:11].decode('latin1').rstrip() if e[8:11].strip() else '')
            s = 0
            for b in e[0:11]:
                s = (((s >> 1) | (s << 7)) + b) & 0xFF
            name = short
            if lfn:
                if lfn_sum != s or sorted(lfn) != list(range(1, lfn_count + 1)):
                    problems.append(f'{path}\\{short}: orphan or mismatched long name')
                else:
                    u = b''.join(lfn[k] for k in sorted(lfn)).decode('utf-16le')
                    name = u.split('\x00')[0]
                lfn = {}
            for ch in ('' if short in ('.', '..') else short.replace('.', '', 1)):
                if not (ch.isupper() or ch.isdigit() or ch in "$%'-_@~`!(){}^#&"):
                    problems.append(f'{path}\\{name}: illegal short-name character {ch!r}')
            cl = struct.unpack_from('<H', e, 20)[0] << 16 | struct.unpack_from('<H', e, 26)[0]
            size = struct.unpack_from('<I', e, 28)[0]
            if short in ('.', '..'):
                if short == '..':
                    want = 0 if parent == root else parent
                    if path and cl != want:
                        problems.append(f'{path}: ".." points to {cl}, expected {want}')
                continue
            key = short.upper()
            if key in seen:
                problems.append(f'{path}: duplicate short name {short}')
            seen.add(key)
            full = path + '\\' + name
            if e[11] & 0x10:
                if show: print(f'<DIR>            {full}')
                walk(cl, full, dcluster)
            else:
                cl_list = chain(cl, full) if cl else []
                need = -(-size // (spc * 512))
                if len(cl_list) != need:
                    problems.append(f'{full}: {size} bytes but {len(cl_list)} clusters (needs {need})')
                files[full] = read_chain(cl_list)[:size]
                if show: print(f'{size:>12}     {full}  ({short})')

    walk(root, '', root)
    used = sum(1 for c in range(2, clusters + 2) if fat[c])
    lost = [c for c in range(2, clusters + 2) if fat[c] and c not in owner]
    if lost:
        problems.append(f'{len(lost)} lost clusters (allocated, used by nothing)')
    fs_info = img[off(info):off(info) + 512]
    hint = struct.unpack_from('<I', fs_info, 488)[0]
    if hint != 0xFFFFFFFF and hint != clusters - used:
        problems.append(f'FSInfo free count {hint}, real {clusters - used}')
    return problems, files

if __name__ == '__main__':
    problems, files = check(sys.argv[1], '--list' in sys.argv)
    for p in problems:
        print('PROBLEM:', p)
    print(f'{len(files)} files checked, {len(problems)} problems')
    sys.exit(1 if problems else 0)
