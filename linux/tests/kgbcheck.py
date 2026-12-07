#!/usr/bin/env python3
"""Helpers of the kgb test suite: parse KGB3 archives, craft hostile archives, tamper with archives.

  kgbcheck.py hdr ARCHIVE                 print the fields of the KGB3 header
  kgbcheck.py samedata A B                compare the data blocks and the block index of two KGB3 archives
  kgbcheck.py evil3 OUT NAME              write an unencrypted KGB3 archive with one file called NAME (UTF-8, '/' = separator)
  kgbcheck.py evil2 SRC OUT NAME          copy a KGB2 archive and rename its first file
  kgbcheck.py flip FILE OFFSET            flip one bit (negative offsets count from the end)
  kgbcheck.py selftest ARCHIVE            check the XXH64 implementation against the header checksum of a KGB3 archive
"""
import struct
import sys

M = (1 << 64) - 1
P1, P2, P3, P4, P5 = 11400714785074694791, 14029467366897019727, 1609587929392839161, 9650029242287828579, 2870177450012600261
BS = chr(92)                                   # the separator of the names inside the archive
MAGIC3 = bytes([75, 0, 71, 0, 66, 0, 51, 0])   # "KGB3" in UTF-16LE


def rotl(x, r):
    return ((x << r) | (x >> (64 - r))) & M


def rnd(acc, inp):
    return (rotl((acc + inp * P2) & M, 31) * P1) & M


def merge(acc, val):
    return ((acc ^ rnd(0, val)) * P1 + P4) & M


def xxh64(d, seed=0):
    n = len(d)
    p = 0
    if n >= 32:
        v = [(seed + P1 + P2) & M, (seed + P2) & M, seed, (seed - P1) & M]
        while p <= n - 32:
            for i in range(4):
                v[i] = rnd(v[i], struct.unpack_from('<Q', d, p + 8 * i)[0])
            p += 32
        h = (rotl(v[0], 1) + rotl(v[1], 7) + rotl(v[2], 12) + rotl(v[3], 18)) & M
        for i in range(4):
            h = merge(h, v[i])
    else:
        h = (seed + P5) & M
    h = (h + n) & M
    while p + 8 <= n:
        h ^= rnd(0, struct.unpack_from('<Q', d, p)[0])
        h = (rotl(h, 27) * P1 + P4) & M
        p += 8
    if p + 4 <= n:
        h ^= (struct.unpack_from('<I', d, p)[0] * P1) & M
        h = (rotl(h, 23) * P2 + P3) & M
        p += 4
    while p < n:
        h ^= (d[p] * P5) & M
        h = (rotl(h, 11) * P1) & M
        p += 1
    h ^= h >> 33
    h = (h * P2) & M
    h ^= h >> 29
    h = (h * P3) & M
    h ^= h >> 32
    return h


FIELDS = [('flags', 12, 'I'), ('algo', 16, 'B'), ('mode', 17, 'B'), ('blockSize', 20, 'I'), ('totalRaw', 24, 'Q'),
          ('blockCount', 32, 'Q'), ('entryCount', 40, 'Q'), ('indexOffset', 48, 'Q'), ('indexStored', 56, 'Q'),
          ('tableOffset', 64, 'Q'), ('tableStored', 72, 'Q'), ('dataOffset', 80, 'Q'), ('dataSize', 88, 'Q')]


def header(path):
    d = open(path, 'rb').read()
    if d[:8] != MAGIC3:
        raise SystemExit('not a KGB3 archive')
    h = {n: struct.unpack_from('<' + f, d, o)[0] for n, o, f in FIELDS}
    h['hdrOk'] = struct.unpack_from('<Q', d, 184)[0] == xxh64(d[:184])
    return d, h


def cmd_hdr(a):
    d, h = header(a[0])
    for k, v in h.items():
        print('%s=%s' % (k, v))


def cmd_samedata(a):
    da, ha = header(a[0])
    db, hb = header(a[1])
    same = all(ha[k] == hb[k] for k in ('algo', 'mode', 'blockSize', 'totalRaw', 'blockCount'))
    data_a = da[ha['dataOffset']:ha['dataOffset'] + ha['dataSize']]
    data_b = db[hb['dataOffset']:hb['dataOffset'] + hb['dataSize']]
    idx_a = da[ha['indexOffset']:ha['indexOffset'] + ha['indexStored']]
    idx_b = db[hb['indexOffset']:hb['indexOffset'] + hb['indexStored']]
    print('parameters equal: %s' % same)
    print('data blocks identical: %s (%d and %d bytes)' % (data_a == data_b, len(data_a), len(data_b)))
    print('block index identical: %s' % (idx_a == idx_b))
    sys.exit(0 if (same and data_a == data_b and idx_a == idx_b) else 1)


def cmd_evil3(a):
    out, name = a[0], a[1].replace('/', BS)
    raw = b'EVIL FILE CONTENT\n'
    block = bytes([0]) + raw                      # PAQ7 block, tag 0 = stored
    idx = struct.pack('<QIIQ', 192, len(block), len(raw), xxh64(raw))
    idx += struct.pack('<Q', xxh64(idx))
    nm = name.encode('utf-16-le')
    ent = struct.pack('<IBBHI', 60 + len(nm), 0, 0, len(nm) // 2, 0x20)
    ent += struct.pack('<QQQQQQ', 0, 0, 0, len(raw), xxh64(raw), 0) + nm
    tab = struct.pack('<IIQQQ', 1, 0, 1, 1, len(raw)) + ent
    tab += struct.pack('<Q', xxh64(tab))
    h = bytearray(192)
    h[0:8] = MAGIC3
    struct.pack_into('<HHI', h, 8, 1, 192, 2)
    h[16] = 7
    h[17] = 0
    struct.pack_into('<IQQQQQQQQQ', h, 20, 1 << 20, len(raw), 1, 1, 192 + len(block), len(idx),
                     192 + len(block) + len(idx), len(tab), 192, len(block))
    struct.pack_into('<Q', h, 184, xxh64(bytes(h[:184])))
    open(out, 'wb').write(bytes(h) + block + idx + tab)


def cmd_evil2(a):
    d = bytearray(open(a[0], 'rb').read())
    nm = a[2].replace('/', BS).encode('utf-16-le')
    pos = 8 + 3 + 4 + 4 + 40        # magic, enabled/algorithm/mode, file count, entry size, offset of the name in the entry
    d[pos:pos + 520] = nm + bytes(520 - len(nm))
    open(a[1], 'wb').write(bytes(d))


def cmd_flip(a):
    d = bytearray(open(a[0], 'rb').read())
    off = int(a[1])
    off = off if off >= 0 else len(d) + off
    d[off] ^= 0x01
    open(a[0], 'wb').write(bytes(d))


def cmd_selftest(a):
    d, h = header(a[0])
    print('header checksum ok: %s' % h['hdrOk'])
    sys.exit(0 if h['hdrOk'] else 1)


if __name__ == '__main__':
    cmds = {'hdr': cmd_hdr, 'samedata': cmd_samedata, 'evil3': cmd_evil3, 'evil2': cmd_evil2, 'flip': cmd_flip, 'selftest': cmd_selftest}
    if len(sys.argv) < 2 or sys.argv[1] not in cmds:
        print(__doc__)
        sys.exit(2)
    cmds[sys.argv[1]](sys.argv[2:])
