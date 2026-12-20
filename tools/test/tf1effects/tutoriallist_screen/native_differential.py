"""Seven EU libtutoriallist functions (the per-frame step, load polling, the keyed text lookup, number drawing, binary search,
page layout and pad handling) against the original instruction words.

The module is loaded at two bases; its imports and its own helpers are controlled doubles that clobber the caller-saved
registers and are compared (registers, HI/LO, memory) at every entry and at exit. No original bytes are embedded here.
"""

import argparse, random, struct, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "common"))
from mips_caller import CallerOracle, STOP
from unicorn.mips_const import UC_CPU_MIPS32_24KF

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--prx", required=True)
p.add_argument("--library", required=True)
p.add_argument("--cases", type=int, default=4096)
p.add_argument("--only", type=lambda v: int(v, 0))
a = p.parse_args()
T = 0x8EFCA00
SP = 0x08810000
DATA = 0x6100
HASH = "166c6bcbf5e26d2eae459714a9a6184e1abd16df1fdfd31f976347c931c07047"
STATE = 0x61A0
IMPORTS = {0x25D0, 0x3790, 0x3A38, 0x3D90, 0x40F8, 0x4118, 0x4120, 0x41D8, 0x4270, 0x4298, 0x42A0, 0x42C8, 0x48E8, 0x48F0,
           0x48F8, 0x49B8, 0x49C8, 0x4A08}
STATE_TARGETS = {0x61A0, 0x61A4, 0x61A6, 0x61A8, 0x61AC, 0x61B0, 0x61B2, 0x61B4, 0x61B6, 0x6214, 0x6244, 0x61B0, 0x6130, 0x617C,
                 0x6260}
# (root, bytes, callees, kind)
ROOTS = [
    (0x8EFCB54, 300, {0x1B70, 0x1F10, 0x21F8, 0x280, 0x48F8, 0x48E8, 0x3D90, 0x49B8}, "step"),
    (0x8EFE570, 168, {0x1C58}, "poll"),
    (0x8EFE708, 236, {0x1E94, 0x1C58, 0x4120, 0x25D0, 0x3790}, "keyed"),
    (0x8EFE43C, 208, {0x42A0}, "number"),
    (0x8EFE894, 124, set(), "find"),
    (0x8EFE910, 744, {0x4270, 0x4298, 0x40F8, 0x1D08, 0x41D8, 0x42C8}, "build"),
    (0x8EFEBF8, 952, {0x3A38, 0x4118, 0x48F0, 0x4A08, 0x49C8}, "input"),
    (0x8EFD0E8, 188, {0x1D08, 0x2610, 0x37E0, 0x3768, 0x3758, 0x3770, 0x3AA8, 0x3BC8, 0x3C70}, "draw"),
    (0x8EFD1A4, 332, {0x1D08, 0x3850, 0x3B78, 0x3BC0, 0x3AF0, 0x3AE8, 0x4270, 0x4280, 0x4350, 0x41D8, 0x42A0, 0x4358}, "draw"),
    (0x8EFD824, 460, {0x1D08, 0x3850, 0x3B78, 0x3BC0, 0x3AF0, 0x3AE8, 0xFF0, 0x4120, 0x4340, 0x4350, 0x4270, 0x4280, 0x1A3C,
                      0x41D8, 0x42A8, 0x4358}, "row"),
]
# A `lui` in a branch-likely delay slot pairs with the use at the branch target, not the next use in address order.
RELOCATION_PAIRS = {0x8EFE910: {(0x8EFE910 - T, 26): [46]}, 0x8EFEBF8: {(0x8EFEBF8 - T, 133): [140]}}
UNREACHABLE = {0x8EFD0E8: set(), 0x8EFD1A4: set(), 0x8EFD824: set(), 0x8EFE894: {0x2C, 0x30}, 0x8EFE910: {0x1E8, 0x1EC, 0x24C}, 0x8EFEBF8: {0x12C, 0x130, 0x2C8, 0x2CC, 0x348}}


def put(buf, off, v, n=4):
    buf[off:off + n] = (v & ((1 << (8 * n)) - 1)).to_bytes(n, "little")


def literal_lui(prx_data, root, size):
    out = {}
    words = struct.unpack("<" + "I" * (size // 4), prx_data[96 + root:96 + root + size])
    for j, w in enumerate(words):
        if w >> 26 == 15 and (w & 0xFFFF) in (0xFF00, 0x6666):
            out[(root, j)] = w & 0xFFFF
    return out


prx_data = open(a.prx, "rb").read()
for root, size, callees, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), set(callees) | (set(callees) & IMPORTS), STATE_TARGETS | {0x1D08 - 0x1D08}, native={},
                     literal_lui=literal_lui(prx_data, root, size), prx_sha256=HASH,
                     relocation_pairs=RELOCATION_PAIRS.get(root + T), cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x08EFCA00, 0x08EEB400):
        for case in range(a.cases):
            rng = random.Random(0xAC000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 8][(case // 3 + 3 * j) % 8] for j in range(8)]
            data = bytearray(rng.randbytes(0x200))
            S = STATE - DATA
            page_small = lambda: rng.choice([0, 0, 1, 2, 3, 5, 7, 8, 9, 10])
            if kind in ("step", "build", "input"):
                put(data, S + 0, rng.choice([0, 1, 2, 3, 4, 5, 0xFFFF, rng.getrandbits(16)]), 2)
                data[S + 4] = rng.choice([0, 1, 0x10, 0x11, 0x20, rng.getrandbits(8)])
                put(data, S + 6, rng.choice([0, 3, 7, 8, 9, 15, 23, 24, rng.getrandbits(16)]), 2)
                for pg in range(2):
                    put(data, S + 8 + 2 * pg, page_small(), 2)
                    put(data, S + 0xC + 2 * pg, rng.choice([0, 0, 1, 2, 3, 7, 8]), 2)
                    put(data, S + 0x10 + 2 * pg, rng.choice([0, 1, 2, 5, 9, 10, 12, 20]) if kind != "build" else rng.choice([0, 0, 1, 3]), 2)
                    for j in range(24):
                        put(data, S + 0x14 + 0x30 * pg + 2 * j, rng.choice([rng.randrange(0, 26), j]), 2)
                widths = rng.choice([[0, 1, 1, 2], [1, 1, 1, 1], [0, 1, 1, 2, 3, 4, 8, 9]])
                for j in range(25):
                    put(data, S + 0x74 + 2 * j, rng.choice(widths), 2)
            if kind == "step":
                data[0x6260 - DATA] = rng.choice([0, 1, 1, 3, 0xFF, 0xFE, rng.getrandbits(8)])
            elif kind == "poll":
                data[0x6260 - DATA] = rng.choice([0, 1, 1, 1, 3, 0xFF, 0xFE, rng.getrandbits(8)])
            elif kind == "keyed":
                keys = sorted(rng.sample(range(0x1000, 0x5000), 4))
                for j in range(4):
                    put(data, 0x6130 - DATA + 12 * j, keys[j], 2)
                    put(data, 0x6130 - DATA + 12 * j + 4, rng.choice([0, 0, rng.getrandbits(32)]))
                state[4] = rng.choice(keys + [0x1020, 0x4400, 0, rng.getrandbits(32), keys[0] | 0x10000])
            elif kind == "number":
                state[6] = rng.choice([0, 1, 5, 9, 10, 11, 99, 100, 12345, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32),
                                       rng.getrandbits(16)])
            elif kind == "row":
                state[7] = rng.choice([0, 1, 7, 8, 9, 23, 24, rng.randrange(0, 25)])
                for j in range(25):
                    put(data, S + 0x74 + 2 * j, rng.choice([0, 1, 2, 3, 9, 0x100]), 2)
            elif kind == "find":
                state[5] = base + DATA + 0x100
                state[6] = rng.choice([0, 1, 2, 3, 4, 5, 7])
                state[7] = rng.choice([2, 4, 6, 8, 12, 0, 1, 3, 0xFFFFFFFE, 0xFFFFFFFC, 0xFFFFFFFF])
                keys = sorted(rng.getrandbits(16) for _ in range(16))
                for j, k in enumerate(keys):
                    put(data, 0x100 + 2 * j, k, 2)
                state[4] = rng.choice([rng.getrandbits(32), keys[rng.randrange(16)], keys[0], keys[-1]])
            regions = [(SP - 160, rng.randbytes(256)), (base + DATA, bytes(data))]
            rate = rng.choice([0.0, 0.5, 1.0])
            limit = 14

            def controlled(oracle, off, before, rate=rate, kind=kind, base=base, limit=limit):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < 40, "callee entered too often"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if off == 0x4120:
                    out[2] = oracle.rng.choice([0, 0, 1, 2, 5])
                elif off == 0x1E94:
                    out[2] = oracle.rng.choice([0xFFFFFFFF, 0, 1, 2, 3])
                elif off == 0x4298:
                    out[2] = oracle.rng.choice([1, 14, 16, 17, 20, 64, 0x10000])
                elif off == 0x40F8:
                    out[2] = oracle.rng.choice([2, 2, 2, 0, 1, oracle.rng.getrandbits(32), 0x102])
                elif off == 0x37E0:
                    out[2] = base + DATA + 0x1D0
                elif off == 0x3A38:
                    out[2] = base + DATA + 0x1D0
                elif off == 0x4118:
                    pressed = oracle.word(base + DATA + 0x1D4)
                    out[2] = oracle.rng.choice([0, pressed, pressed & oracle.rng.getrandbits(16), oracle.rng.getrandbits(32)])
                elif oracle.rng.random() < rate:
                    out[2] = oracle.rng.choice([oracle.rng.getrandbits(32), 0, 1, 0xFFFFFFFF])
                return out

            if kind == "input":
                put(data, 0x1D0, 0, 4)
                put(data, 0x1D4, rng.choice([0, 1, 0x10, 0x40, 0x83A0, 0x2000, 0x4000, 0x5050, rng.getrandbits(16), rng.getrandbits(32)]), 4)
                put(data, 0x1D8, 0, 4)
                put(data, 0x1DC, rng.choice([0, 0x10, 0x40, 0x50, 0x2000, rng.getrandbits(16), rng.getrandbits(32)]), 4)
                regions = [(SP - 160, rng.randbytes(256)), (base + DATA, bytes(data))]
            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage(UNREACHABLE.get(root + T, ()))
