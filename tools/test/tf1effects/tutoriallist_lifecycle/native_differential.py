"""Ten EU libtutoriallist functions (module entry, start, shutdown, selection, table preparation, file buffer and load
helpers, key comparison) against the original instruction words.

The module is loaded at two bases; its imports and its own helpers are controlled doubles that clobber the caller-saved
registers and are compared (registers, HI/LO, memory) at every entry and at exit. No original bytes are embedded here.
"""

import argparse, random, sys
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
# (root, bytes, callees, relocated targets, kind)
ROOTS = [
    (0x8EFCA00, 8, set(), set(), "args"),
    (0x8EFCA08, 332, {0x2610, 0x2738, 0x2740, 0x39F0, 0x2720, 0x49A8, 0x4998, 0x4300, 0x42F0, 0x4340, 0x4120, 0x42E0, 0x4310, 0x1B0C},
     {0x61A0, 0x6100, 0x624C, 0x6250, 0x6248, 0x61A6}, "start"),
    (0x8EFCC80, 72, {0x1C18, 0x2748, 0x2750}, {0x624C, 0x6250}, "args"),
    (0x8EFCCC8, 44, set(), {0x61A4, 0x61A6}, "args"),
    (0x8EFE50C, 100, {0x2610, 0x2638}, {0x6260, 0x6130, 0x1E84}, "args"),
    (0x8EFE618, 8, {0x1C20}, set(), "args"),
    (0x8EFE620, 56, {0x3A08}, {0x6258, 0x6248}, "buffer"),
    (0x8EFE658, 176, {0x36A0, 0x3A00, 0x3668}, {0x6258, 0x6260, 0x6160, 0x6248, 0x1DF4}, "load"),
    (0x8EFE7F4, 144, {0x3780}, {0x6260}, "loaded"),
    (0x8EFE884, 16, set(), set(), "args"),
]
# A `lui` in a branch-likely delay slot pairs with the use at the branch target, which is not the next use in address order.
RELOCATION_PAIRS = {0x8EFCA08: {(0x8EFCA08 - T, 12): [35]}}
LITERAL_LUI = {0x8EFCA08: {(0x8EFCA08 - T, 17): 0x20, (0x8EFCA08 - T, 31): 0x20}}


def put(buf, off, v, n=4):
    buf[off:off + n] = (v & ((1 << (8 * n)) - 1)).to_bytes(n, "little")


for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), set(callees), targets, native={}, literal_lui=LITERAL_LUI.get(root + T), prx_sha256="166c6bcbf5e26d2eae459714a9a6184e1abd16df1fdfd31f976347c931c07047",
                     relocation_pairs=RELOCATION_PAIRS.get(root + T), cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x08EFCA00, 0x08EEB400):
        for case in range(a.cases):
            rng = random.Random(0xAB000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 8][(case // 3 + 3 * j) % 8] for j in range(8)]
            data = bytearray(rng.randbytes(0x200))
            if kind == "start":
                state[4] = rng.choice([0, 1, 7, 8, 9, 0xFFFF, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])
                state[5] = rng.choice([0, 0, rng.getrandbits(32)])
            elif kind == "buffer":
                put(data, 0x6258 - DATA, rng.choice([0, 0, rng.getrandbits(32)]))
            elif kind == "load":
                put(data, 0x6258 - DATA, rng.choice([0, 0, 0, rng.getrandbits(32)]))
                data[0x6260 - DATA] = rng.getrandbits(8)
            elif kind == "loaded":
                state[4] = rng.choice([0, rng.getrandbits(32)])
                state[5] = rng.choice([0, 1, 100, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32)])
                data[0x6260 - DATA] = rng.getrandbits(8)
            elif kind == "args":
                if root + T == 0x8EFCCC8:
                    data[0x61A4 - DATA] = rng.getrandbits(8)
                if root + T == 0x8EFE884:
                    pass
            regions = [(SP - 128, rng.randbytes(160)), (base + DATA, bytes(data))]
            if root + T == 0x8EFE884:
                state[4], state[5] = base + DATA + 2 * rng.randrange(0, 0x100), base + DATA + 2 * rng.randrange(0, 0x100)
            rate = rng.choice([0.0, 0.5, 1.0])

            def controlled(oracle, off, before, rate=rate, kind=kind):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < 3, "callee entered too often"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if off == 0x4120:
                    out[2] = oracle.rng.choice([0, 0, 1, 2, 5])
                elif off in (0x36A0,):
                    out[2] = oracle.rng.choice([0, 0x1000, oracle.rng.getrandbits(32)])
                elif oracle.rng.random() < rate:
                    out[2] = oracle.rng.choice([oracle.rng.getrandbits(32), 0, 1, 0xFFFFFFFF])
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
