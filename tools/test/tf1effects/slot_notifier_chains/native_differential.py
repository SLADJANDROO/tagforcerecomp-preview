"""Ten EU duel routines that look up a slot value or flag and then notify, forward or loop over native calls, against the original instruction words.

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
RECORDS = 0x10E4EC
# (root, bytes, callees, relocated targets, kind)
RELOCATION_PAIRS = {0x9E94098: {(0x9E94098 - T, 7): [10]}}
LITERAL_LUI = {
    0x9EAA930: {(0x9EAA930 - T, 17): 0x8000, (0x9EAA930 - T, 19): 0x450},
    0x9EAA9AC: {(0x9EAA9AC - T, 17): 0x8000, (0x9EAA9AC - T, 19): 0x450},
}
ROOTS = [
    (0x9EAA930, 124, {0x9F46898, 0x9F2CEC8, 0x9EB5640}, set(), "args"),
    (0x9EAA9AC, 124, {0x9F4694C, 0x9F2CFDC, 0x9EB5640}, set(), "args"),
    (0x9F02244, 124, {0x9F46898, 0x9F3592C, 0x9F28B88}, set(), "ref"),
    (0x9F14A48, 112, {0x9F4F01C, 0x9EB4918, 0x9F0FB30}, set(), "ref"),
    (0x9F25A84, 112, {0x9F4C704, 0x9F28A10, 0x9F28AE8}, set(), "args"),
    (0x9F3A5C8, 124, {0x9F447E4, 0x9F44DC8}, {0x110444, 0x10E602, 0x10F5AE, 0x10D8CC}, "flags"),
    (0x9EF70D8, 124, {0x9E998C4, 0x9EB481C, 0x9F358C0}, {0x10CF88, 0x111D1C}, "state"),
    (0x9EA8C5C, 124, {0x9F467F0, 0x9F28A68, 0x9F28AB0}, {0x10E4EC}, "args"),
    (0x9EDF340, 128, {0x9F43D74, 0x9F4E708, 0x9F24428}, set(), "ref"),
    (0x9F41668, 128, {0x9F62D88, 0x9F62DD0}, {0x10D0C2, 0x110450, 0x10D8D0, 0x10D8CC}, "toggle"),
]


for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, literal_lui=LITERAL_LUI.get(root + T),
                     relocation_pairs=None, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFF000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 8][(case // 3 + 3 * j) % 8] for j in range(8)]
            recs = bytearray(rng.randbytes(0x100)) + bytearray(rng.randbytes(0x3000))
            glob = bytearray(rng.randbytes(0x400))
            pend = bytearray(rng.randbytes(0x900))      # 0x10D000..
            low = bytearray(rng.randbytes(0x200))       # 0x10CE00..
            if kind == "state":
                low[0x188:0x18C] = rng.choice([0x7F, 0x80, rng.getrandbits(32)]).to_bytes(4, "little")
            if kind == "toggle" and rng.random() < 0.5:
                pend[0x8D0:0x8D4] = bytes(4)
            if kind == "flags":
                recs[0x2058] = (recs[0x2058] & ~1) | rng.getrandbits(1)
            if kind in ("ref", "state"):
                state[4] = base + RECORDS + 4 * rng.randrange(0, 0x200)
            rate = rng.choice([0.0, 0.1, 0.5, 0.9, 1.0])
            regions = [(SP - 128, rng.randbytes(160)), (base + 0x10CE00, bytes(low)), (base + 0x10D000, bytes(pend)),
                       (base + 0x111C00, bytes(glob)), (base + RECORDS - 0x100, bytes(recs))]

            def controlled(oracle, off, before, rate=rate):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < 30, "callee entered too often"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if off == 0x9F4C704 - T:
                    out[2] = oracle.rng.choice([0, 1, 2, 3, 5, 0xFFFFFFFF, 0x80000000])
                elif oracle.rng.random() < rate:
                    out[2] = oracle.rng.choice([oracle.rng.getrandbits(32), 0, 1, 2, 9, 0xFFFFFFFF, 0x80000000])
                else:
                    out[2] = 0
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
