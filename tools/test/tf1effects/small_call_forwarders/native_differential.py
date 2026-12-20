"""Ten small EU duel routines built around native calls (forwarders, a table loop, effect-list pruners, a result-table
filler) and one classifier of a packed reference, against the original instruction words.

Arguments, tables and effect lists are random guest memory steered to both sides of every branch; native callees are
controlled doubles that clobber the caller-saved registers, compared (registers, HI/LO, memory) at every entry and at
exit. No original bytes are embedded here.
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
T = 0x9E6B800
SP = 0x08810000
RECORDS, BLOCK = 0x10E4EC, 0x113000
ENTRIES = RECORDS + 0x276C
# A `lui` in a branch delay slot pairs with the use at the branch target, which can lie earlier in address order.
RELOCATION_PAIRS = {
    0x9F44B90: {(0x9F44B90 - T, 24): [10]},
    0x9F44874: {(0x9F44874 - T, 23): [6]},
    0x9E88090: {(0x9E88090 - T, 18): [8]},
    0x9F0BE28: {(0x9F0BE28 - T, 21): [5]},
}
# (root, bytes, callees, relocated targets, kind)
ROOTS = [
    (0x9E6EC40, 64, {0x9E6EB94, 0x9E6EC80}, set(), "pair"),
    (0x9EB47D8, 68, {0x9EB4574, 0x9EB4870}, set(), "record"),
    (0x9E726F0, 80, {0x9F55A98, 0x9F4D840}, set(), "either"),
    (0x9E99428, 80, {0x9F62E50, 0x9E99344}, {0x111D00, 0x111D04, 0x111D0C}, "publish"),
    (0x9F4160C, 92, {0x9F43844, 0x9F62D88}, {0x10D0C0, 0x10D0C2, 0x10D0C4, 0x10D0C6, 0x10D8CC}, "flush"),
    (0x9F44B90, 116, {0x9F442E0}, {0x11045A, RECORDS}, "kindthree"),
    (0x9F44874, 112, {0x9F442E0}, {RECORDS}, "keepcode"),
    (0x9E88090, 100, {0x9E87760}, {0xFEE60}, "table"),
    (0x9F0BE28, 104, {0x9F0BD90}, {0x10D080, 0x10D078, 0x10C9E0}, "fill"),
    (0x9EB5D24, 244, set(), set(), "reference"),
]
CARDS = [0x1282, 0x1A7A, 0x1A02, 0x15B8, 0x13F5, 0x14E2, 0x140C, 0x1457, 0x1452, 0x144C, 0x1449, 0x1315]


def put(buf, off, v, n=4):
    buf[off:off + n] = (v & ((1 << (8 * n)) - 1)).to_bytes(n, "little")


def build_list(rng, recs, kinds, codes):
    n = rng.choice([0, 1, 1, 2, 3, 4])
    if n == 0:
        return 0
    idx = sorted(rng.sample(range(1, 0x70), n))
    for k, i in enumerate(idx):
        at = 0x100 + ENTRIES - RECORDS + 8 * i
        put(recs, at, rng.choice(codes) if rng.random() < 0.7 else rng.getrandbits(16), 2)
        recs[at + 2] = (rng.getrandbits(4) << 4) | rng.choice(kinds)
        recs[at + 3] = rng.getrandbits(8)
        put(recs, at + 4, rng.getrandbits(16), 2)
        put(recs, at + 6, idx[k + 1] if k + 1 < n else 0, 2)
    return idx[0]


for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, literal_lui=None,
                     relocation_pairs=RELOCATION_PAIRS.get(root + T), cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFF000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 8][(case // 3 + 3 * j) % 8] for j in range(8)]
            recs = bytearray(rng.randbytes(0x100)) + bytearray(rng.randbytes(0x3000))
            glob = bytearray(rng.randbytes(0x400))      # 0x111C00..
            pend = bytearray(rng.randbytes(0x900))      # 0x10D000..
            block = bytearray(rng.randbytes(0x400))
            ret_value = {}
            R = 0x100
            if kind == "record":
                ptr = base + BLOCK + 4 * rng.randrange(0, 0x30)
                ret_value[0x9EB4574] = rng.choice([0, ptr, ptr, ptr])
                put(block, ptr - base - BLOCK + 8, rng.choice([0, 0, rng.getrandbits(32)]))
            elif kind == "either":
                state[5] = rng.choice([state[5], 0, 0x10000, 0x12345, 0xFFFF])
                ret_value[0x9F55A98] = rng.choice([0, 0, 1, rng.getrandbits(32)])
                ret_value[0x9F4D840] = rng.choice([0, 1, rng.getrandbits(32)])
            elif kind == "publish":
                state[7] = rng.choice([0, 1, 7, 8, 9, 10, 100, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32)])
            elif kind == "flush":
                put(pend, 0xC0, rng.choice([0x8000, 0, rng.getrandbits(16), 0xFFFF]), 2)
            elif kind == "kindthree":
                state[4] = rng.choice([0, 1, 2, rng.randrange(0, 12), rng.getrandbits(4)])
                head = build_list(rng, recs, [0, 1, 2, 3, 3, 4, 5, 6, 7, 0xF], [0x164F, 0x1111])
                put(recs, R + 0x11045A - RECORDS + 4 * state[4], head, 2)
            elif kind == "keepcode":
                slot = base + RECORDS + 0x30 + 20 * rng.randrange(0, 11)
                state[4] = slot
                head = build_list(rng, recs, [0, 1, 2, 3, 4, 5, 6, 7, 0xA, 0xF], [0x164F, 0x164F, 0x1111])
                put(recs, slot - base - RECORDS + R + 0xA, head, 2)
            elif kind == "table":
                pass
            elif kind == "fill":
                put(pend, 0x80, rng.choice([0, 1, 3, 4, 5, 6, 7, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)]))
            elif kind == "reference":
                ptr = base + BLOCK + 8 * rng.randrange(0, 0x30)
                state[4] = ptr
                at = ptr - base - BLOCK
                card = rng.choice(CARDS + [0x1282, rng.getrandbits(16)])
                put(block, at, card, 2)
                hw = rng.getrandbits(16)
                kindv = rng.choice([0x22, 0x22, 2, 2, 5, rng.getrandbits(6)])
                if card == 0x1282 and rng.random() < 0.6:
                    kindv = 2
                hw = (hw & ~0xFC0) | (kindv << 6)
                put(block, at + 2, hw, 2)
                block[at + 3] = rng.getrandbits(8) if rng.random() < 0.5 else (rng.getrandbits(8) & ~0x30) | (rng.choice([2, 2, 0, 1, 3]) << 4)
            regions = [(SP - 128, rng.randbytes(160)), (base + 0x10D000, bytes(pend)), (base + 0x111C00, bytes(glob)),
                       (base + RECORDS - 0x100, bytes(recs)), (base + BLOCK, bytes(block))]
            limit = 200 if kind == "table" else 8
            stopper = rng.random()
            stop_at = rng.randrange(0, 182) if stopper < 0.5 else None

            def controlled(oracle, off, before, base=base, ret_value=ret_value, limit=limit, stop_at=stop_at, kind=kind):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < limit, "callee entered too often"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if off + T in ret_value:
                    out[2] = ret_value[off + T]
                if kind == "table":
                    out[2] = 1 if stop_at is not None and n == stop_at else 0
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
