"""Converts a Steam Address Library .bin to the Epic Games Store build of the same Skyrim version.

  python Tools/Scripts/epic_addrlib.py <steam SkyrimSE.exe> <epic SkyrimSE.exe> <steam versionlib.bin> <out.bin>
  python Tools/Scripts/epic_addrlib.py <steam SkyrimSE.exe> <epic SkyrimSE.exe>      only check the match

Both builds come from the same source, so functions are paired in .pdata order and data through the code that
references it. IDs that can't be placed with certainty are left out and listed, never guessed.
"""

import bisect
import collections
import re
import struct
import sys
from pathlib import Path

import addrlib

RIP = re.compile(rb"(?=[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](....))", re.S)  # modrm of [rip+disp32]
CALL = re.compile(rb"(?=[\xe8\xe9](....))", re.S)
RTTI = re.compile(rb"\.\?A[VUW][^\0]+@@\0")  # name inside a type descriptor, which starts 16 bytes earlier
SIDE = 4  # references that must agree on each side of an unreferenced address


class Exe:
    def __init__(self, path):
        b = Path(path).read_bytes()
        nt = struct.unpack_from("<I", b, 60)[0]
        count, opt = struct.unpack_from("<H", b, nt + 6)[0], struct.unpack_from("<H", b, nt + 20)[0]
        img = bytearray(struct.unpack_from("<I", b, nt + 80)[0])
        self.sections = []
        for i in range(count):
            size, va, raw, ptr = struct.unpack_from("<4I", b, nt + 24 + opt + 40 * i + 8)
            n = min(size, raw)
            img[va:va + n] = b[ptr:ptr + n]
            self.sections.append((va, va + size))
        self.img = bytes(img)
        va, size = struct.unpack_from("<2I", b, nt + 24 + 112 + 3 * 8)  # exception directory
        entries = (struct.unpack_from("<3I", img, va + i) for i in range(0, size, 12))
        self.funcs = [f for f in entries if f[0]]

    def section(self, rva):
        return next((i for i, (a, b) in enumerate(self.sections) if a <= rva < b), None)

    def key(self, f):
        """Address independent: length and unwind codes."""
        u = f[2]
        return f[1] - f[0], self.img[u:u + 4 + 2 * ((self.img[u + 2] + 1) & ~1)]


def pair_functions(s, e, window=8, search=4000):
    a, b = [s.key(f) for f in s.funcs], [e.key(f) for f in e.funcs]

    def same(i, j):
        x, y = s.img[s.funcs[i][0]:s.funcs[i][1]][:400], e.img[e.funcs[j][0]:e.funcs[j][1]][:400]
        return a[i] == b[j] and sum(p == q for p, q in zip(x, y)) >= 0.45 * len(x)

    def resync(i, j):
        for d in range(1, search):
            for di in range(d + 1):
                k, m = i + di, j + d - di
                if len(a) - k >= window and a[k:k + window] == b[m:m + window] and all(same(k + n, m + n) for n in range(3)):
                    return k, m
        return len(a), len(b)

    pairs, i, j = [], 0, 0
    while i < len(a) and j < len(b):
        if same(i, j):
            pairs.append((s.funcs[i][0], s.funcs[i][1], e.funcs[j][0]))
            i, j = i + 1, j + 1
        else:
            i, j = resync(i, j)
    return pairs


class Mapping:
    def __init__(self, s, e):
        self.s, self.pairs = s, pair_functions(s, e)
        self.starts = [p[0] for p in self.pairs]
        funcs, votes = {p[0]: p[2] for p in self.pairs}, collections.defaultdict(collections.Counter)
        self.calls = collections.Counter()
        for a, end, ea in self.pairs:
            x, y = s.img[a:end], e.img[ea:ea + end - a]
            for pattern, code in ((RIP, False), (CALL, True)):
                for m in pattern.finditer(x):
                    p = m.start() + 1
                    if p + 4 > len(x) or x[p - 1] != y[p - 1]:
                        continue
                    t, u = a + p + 4 + struct.unpack_from("<i", x, p)[0], ea + p + 4 + struct.unpack_from("<i", y, p)[0]
                    sec = s.section(t) if 0 <= t < len(s.img) else None
                    if sec is None or (sec == 0) != code or sec > 2 or e.section(u) != sec:
                        continue
                    if t in funcs:
                        self.calls[funcs[t] == u] += 1
                    elif x[p:p + 4] != y[p:p + 4]:  # unchanged bytes are mostly constants that look like a reference
                        votes[t][u - t] += 1
        best = ((t, c.most_common(1)[0], sum(c.values())) for t, c in votes.items())
        self.refs = {t: d for t, (d, n), total in best if n > 0.7 * total}
        self.points = sorted(self.refs)
        names = [{m[0]: m.start() - 16 for m in RTTI.finditer(x.img)} for x in (s, e)]
        self.rtti = {rva: names[1][n] for n, rva in names[0].items() if n in names[1]}

    def neighbours(self, rva, skip=False):
        """Offset shared by the nearest references on both sides, or None."""
        i = bisect.bisect_left(self.points, rva)
        around = self.points[max(i - SIDE, 0):i] + self.points[i + skip:i + skip + SIDE]
        offsets = {self.refs[p] for p in around}
        same_section = len({self.s.section(p) for p in around + [rva]}) == 1
        return offsets.pop() if len(around) == 2 * SIDE and len(offsets) == 1 and same_section else None

    def __call__(self, rva):
        i = bisect.bisect_right(self.starts, rva) - 1
        if i >= 0 and rva < self.pairs[i][1]:
            return self.pairs[i][2] + rva - self.starts[i]
        if rva in self.rtti:
            return self.rtti[rva]
        if rva in self.refs:
            return rva + self.refs[rva]
        if self.s.section(rva) == 0:  # leaf function nobody calls directly: only between equally shifted neighbours
            if 0 <= i < len(self.pairs) - 1:
                before, after = (self.pairs[k][2] - self.pairs[k][0] for k in (i, i + 1))
                return rva + before if before == after else None
            return None
        offset = self.neighbours(rva)
        return None if offset is None else rva + offset


def main():
    if len(sys.argv) not in (3, 5):
        sys.exit(__doc__)
    s, e = Exe(sys.argv[1]), Exe(sys.argv[2])
    m = Mapping(s, e)
    matched = len(m.pairs) / len(s.funcs)
    print(f"functions: {len(m.pairs)}/{len(s.funcs)} paired, calls: {m.calls[True]} agree, {m.calls[False]} don't")
    guesses = [(m.neighbours(p, skip=True), m.refs[p]) for p in m.points]
    known = [g == r for g, r in guesses if g is not None]
    print(f"blind check of the neighbour rule: {sum(known)}/{len(known)} right")
    if matched < 0.99 or m.calls[False] > 0.001 * m.calls[True]:
        sys.exit("The executables don't match well enough, are they the same game version?")
    if len(sys.argv) == 3:
        return

    ids = addrlib.load(sys.argv[3])
    out = {i: m(rva) for i, rva in ids.items()}
    missing = sorted(i for i, rva in out.items() if rva is None)
    header = Path(sys.argv[3]).read_bytes()[4:20]
    table = [out.get(i) or 0 for i in range(max(ids) + 1)]
    Path(sys.argv[4]).write_bytes(
        struct.pack("<i", 5) + header + b"SkyrimSE.exe".ljust(64, b"\0") + struct.pack("<QI", 8, len(table)) + struct.pack(f"<{len(table)}I", *table))
    print(f"{len(ids) - len(missing)} of {len(ids)} IDs written")

    client = Path(__file__).resolve().parents[2] / "Code" / "client"
    used = {int(i) for p in client.rglob("*") if p.suffix in (".h", ".cpp")
            for i in re.findall(r"(?:VersionDbPtr<[^;\n]*>\s*[\w:]+|RttiLocator<\w+>\s*\w+|POINTER_SKYRIMSE)\s*[({][^;]*?\b(\d{4,6})[)}]", p.read_text("utf-8", "replace"))}
    absent = sorted(used - ids.keys())
    print(f"IDs used by the client: {len(used)}, lost: {sorted(used & set(missing)) or 'none'}, not in the Steam library either: {absent or 'none'}")


if __name__ == "__main__":
    main()
