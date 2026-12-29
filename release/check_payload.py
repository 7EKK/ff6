#!/usr/bin/env python3
"""check_payload.py: prove that what is released carries none of the cartridges' data, nor the disc's.

    check_payload.py --data FILE... --in PATH...

The game is built without its data: the code is ours, and the data is made of the player's own files on the first launch.
This takes each FILE (the ROMs, the disc's image, the game.dat made of them) in windows of 32 bytes, keeps those with enough
different bytes to mean something, and fails if one is found at any place in any file of a PATH. Folders are gone through, and
zips (an .apk, an .ipa) are looked into. A window that is all text is passed over, and so are those that any program may
hold: numbers that go up by the same each time (compilers make such tables), and the tables of the deflate standard (RFC 1951,
3.2.5). So is the place of the hand on the screen for names, which some compilers work out beforehand of the game's own C.

It also fails on the name of the home folder of whoever builds it.
"""
import io
import multiprocessing
import os
import struct
import sys
import zipfile

WIN = 32
STEP = 32
SECTOR = 2352                           # (a disc's: one window of each, in the middle)
PART = 1 << 20                          # (of a file, looked through by one process)
AT_ONCE = max(1, min(6, (os.cpu_count() or 2) // 2))
BIG = 32 << 20                          # (a larger cartridge: every 256 bytes)


def is_text(w):
    return all(32 <= b < 127 or b in (0, 9, 10, 13) for b in w)


def name_grid(first_y):
    """where the hand stands on the screen for names (MenuNameHandPlace): ten columns by seven rows, 16 dots apart, 8 more
    after the fifth"""
    return bytes(b for row in range(10) for column in range(10)
                 for b in (0x38 + 16 * column + (8 if column >= 5 else 0), first_y + 16 * row & 0xFF))


WORKED_OUT = name_grid(0x38)            # (the American version's begins two rows further down)


def steady(w):
    """bytes, or pairs of them, that go up by the same each time"""
    return any(len({(w[i + size] - w[i]) & 0xFF for i in range(0, WIN - size, size)}) == 1 for size in (1, 2))


def counts(w):
    """bytes that go up by one each, after zeros or not, or 16-bit numbers that do, in either byte order, from an even or an
    odd place"""
    b = w.lstrip(b'\0')
    if all(y - x == 1 for x, y in zip(b, b[1:])):
        return True
    for at in (0, 1):
        for e in '<>':
            n = struct.unpack_from('%s%dH' % (e, (len(w) - at) // 2), w, at)
            if all(b - a == 1 for a, b in zip(n, n[1:])):
                return True
    return False


def deflate_tables():
    """the lengths and distances copies start from, each in either byte order"""
    length, distance = [3 + i for i in range(8)], [1, 2, 3, 4]
    for bits in range(1, 6):
        length += [(4 + i << bits) + 3 for i in range(4)]
    for bits in range(1, 14):
        distance += [(2 + i << bits) + 1 for i in range(2)]
    return [struct.pack('%s%dH' % (e, len(t)), *t) for t in (length + [258], distance) for e in '<>']


def windows(path):
    size = os.path.getsize(path)
    with open(path, 'rb') as f:
        if path.endswith('.bin'):
            for o in range(SECTOR // 2, size - WIN, SECTOR):
                f.seek(o)
                yield o, f.read(WIN)
        else:
            d = f.read()
            for o in range(0, size - WIN + 1, 256 if size > BIG else STEP):
                yield o, d[o:o + WIN]


def files(path, name):
    if os.path.isdir(path):
        for d, _, names in sorted(os.walk(path)):
            for n in sorted(names):
                p = os.path.join(d, n)
                if not os.path.islink(p):
                    yield from files(p, os.path.relpath(p, path))
        return
    with open(path, 'rb') as f:
        body = f.read()
    yield name, body
    if body[:4] == b'PK\3\4':
        with zipfile.ZipFile(io.BytesIO(body)) as z:
            for n in z.namelist():
                yield name + '!' + n, z.read(n)


def meant(w):
    """it means something, and no other program would hold it"""
    return len(set(w)) >= 12 and not is_text(w) and not any(w in t for t in STANDARD) and not counts(w) and not steady(w) \
        and w not in WORKED_OUT


def windows_of(job):
    i, path = job
    found = {}
    for o, w in windows(path):
        if w not in found and meant(w):
            found[w] = (i, o)
    return found


def look_through(job):
    """where windows of the data are in one part of a file: the parts overlap, so none is missed between two"""
    name, body, start, end = BODIES[job[0]] + job[1:]
    return name, [(o, LOOK[body[o:o + WIN]]) for o in range(start, end) if body[o:o + 8] in HEADS and body[o:o + WIN] in LOOK]


STANDARD = deflate_tables()
LOOK, HEADS, BODIES = {}, set(), []         # (each process has them from the one that started it)


def main():
    global HEADS
    a = sys.argv[1:]
    if a[:1] != ['--data'] or '--in' not in a:
        sys.exit(__doc__)
    data, tops = a[1:a.index('--in')], a[a.index('--in') + 1:]
    if not data or not tops:
        sys.exit(__doc__)
    start = multiprocessing.get_context('fork')
    with start.Pool(AT_ONCE) as pool:
        for found in pool.imap_unordered(windows_of, enumerate(data)):
            for w, at in found.items():
                LOOK.setdefault(w, at)
    HEADS = {w[:8] for w in LOOK}               # (most places are done with after 8 bytes)
    home = os.path.basename(os.path.expanduser('~')).encode()
    bad = n = size = 0
    jobs = []
    for top in tops:
        for name, body in files(top, os.path.basename(top)):
            name = os.path.join(os.path.basename(top), name)
            n += 1
            size += len(body)
            if os.path.basename(name) == 'game.dat' or name.endswith(('.str', '.sfc', '.gba', '.rom')):
                print("%s is a game's data" % name)
                bad += 1
                continue
            if home in body:
                print('%s names the home folder of whoever built it' % name)
                bad += 1
            last = len(body) - WIN + 1
            jobs += [(len(BODIES), o, min(o + PART, last)) for o in range(0, last, PART)]
            BODIES.append((name, body))
    hits = {}
    with start.Pool(AT_ONCE) as pool:
        for name, found in pool.imap(look_through, jobs):
            for o, (i, at) in found:
                hits[name] = hits.get(name, 0) + 1
                if hits[name] <= 5:
                    print('%s+0x%X: %s 0x%X' % (name, o, os.path.basename(data[i]), at))
    bad += sum(hits.values())
    if not n:
        sys.exit('check_payload: no files in %s' % ' '.join(tops))
    if bad:
        sys.exit("check_payload: not to be given away")
    print('check_payload: clean (%d files, %.1f MB, against %d windows)' % (n, size / 1e6, len(LOOK)))


if __name__ == '__main__':
    main()
