"""Ten EU slot and reference probes against original instruction words.

Arguments, player records, override words, state words and the memory each helper reads are random guest
memory steered to both sides of every test; native callees are controlled doubles entered at most once,
compared (registers, HI/LO, memory) at the boundary and at exit. No original bytes are embedded here.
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
TABLE, RECORDS, BLOCK, GLOBALS = 0x10C000, 0x10E4EC, 0x113000, 0x111C00
SP = 0x08810000
OV = {TABLE + 0x5A0, TABLE + 0x5BC, TABLE + 0x66E}
# (root, bytes, callees (absolute), relocated targets, kind)
ROOTS = [
    (0x9E77828, 152, {0x9F4C490}, {GLOBALS + 0x60, GLOBALS + 0x6C}, "turnwindow"),
    (0x9EC5328, 152, {0x9F538AC}, {RECORDS, RECORDS + 0x38}, "confirmedother"),
    (0x9ECB524, 152, {0x9F4AAF8}, {RECORDS, RECORDS + 0x38}, "slotchecked"),
    (0x9E7E340, 156, {0x9F679C0}, {RECORDS, RECORDS + 0x38}, "listedwithout"),
    (0x9E97184, 156, {0x9F4E708}, {GLOBALS + 0x60, RECORDS + 0x38}, "turnkey"),
    (0x9EDC070, 148, {0x9F67950}, {RECORDS}, "cardopp"),
    (0x9EE23A0, 148, {0x9F67950}, {RECORDS}, "cardsame"),
    (0x9EF1598, 156, {0x9F2C388}, {RECORDS}, "notifya"),
    (0x9F0748C, 156, {0x9F3592C}, {RECORDS}, "notifyb"),
    (0x9EBEF58, 160, {0x9F4679C}, {RECORDS, RECORDS + 0x38}, "effectslot"),
]
ZERO_OR_RANDOM = {0x9F4C490, 0x9F538AC, 0x9F4AAF8, 0x9F679C0, 0x9F4E708, 0x9F67950, 0x9F4679C}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xF9000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            if case % 3 == 0:
                state[4:12] = [[0, 1, 2, 0xFFFF, 0x80000000, 0xFFFFFFFF, 5, 0x1F][(case // 3 + 3 * j) % 8] for j in range(8)]
            table = bytearray(rng.randbytes(0x1200))
            glob = bytearray(rng.randbytes(0x200))
            records = bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x400))
            def put(buf, off, v):
                buf[off:off + 4] = (v & 0xFFFFFFFF).to_bytes(4, "little")
            def put2(buf, off, v):
                buf[off:off + 2] = (v & 0xFFFF).to_bytes(2, "little")
            def rd2(buf, off):
                return int.from_bytes(buf[off:off + 2], "little")
            def refptr():
                return base + BLOCK + 4 * rng.randrange(0, 0x30)
            def slotval(side, slot):
                at = side * 0xFAC + 0x30 + slot * 20
                return ((records[at + 1] >> 5) & 1) + 2 * ((rd2(records, at + 2) >> 6) & 0xFF)
            ret_value = {}
            if kind == "turnwindow":
                state[4] = refptr()
                at = state[4] - base - BLOCK
                put(glob, 0x60, rng.choice([0, 1, rng.getrandbits(32)]))
                put(glob, 0x6C, rng.choice([0, 1, 2, 3, 5, rng.getrandbits(32)]))
                if rng.random() < 0.6:
                    block[at + 2] = (block[at + 2] & 0xFE) | (int.from_bytes(glob[0x60:0x64], "little") & 1)
            elif kind in ("confirmedother", "slotchecked", "listedwithout", "turnkey"):
                state[4] = refptr() if kind in ("confirmedother", "slotchecked") else rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                at = state[4] - base - BLOCK if kind in ("confirmedother", "slotchecked") else 0
                if kind in ("confirmedother", "slotchecked"):
                    state[5] = rng.choice([0, 1])
                    if rng.random() < 0.5:
                        block[at + 2] = (block[at + 2] & 0xFE) | state[5]
                    state[6] = rng.randrange(0, 10)
                    sd, sl = state[5], state[6]
                elif kind == "listedwithout":
                    state[5] = rng.randrange(0, 10)
                    sd, sl = state[4] & 1, state[5]
                else:
                    state[5] = rng.randrange(0, 5)
                    state[6] = rng.randrange(-2, 7) & 0xFFFFFFFF
                    sd, sl = state[4] & 1, (state[5] + state[6]) & 0xFFFFFFFF
                    if sl >= 1 << 31:
                        sl = 0
                    sl = min(sl, 9)
                    put(glob, 0x60, rng.choice([0, 1]))
                if rng.random() < 0.3:
                    put2(records, sd * 0xFAC + 0x30 + sl * 20, rd2(records, 0) & 0xE000)
                if rng.random() < 0.5:
                    put2(records, sd * 0xFAC + 0x38 + sl * 20, 0)
            elif kind in ("cardopp", "cardsame"):
                state[4] = refptr()
                at = state[4] - base - BLOCK
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | ((0x16 if rng.random() < 0.7 else rng.getrandbits(6)) << 6))
                owner = block[at + 2] & 1
                if rng.random() < 0.7:
                    block[at + 0x15] = (block[at + 0x15] & 0xFD) | ((owner ^ (1 if kind == "cardopp" else 0)) << 1)
                block[at + 0x16] = (block[at + 0x16] & 0x87) | ((0xE if rng.random() < 0.7 else rng.getrandbits(4)) << 3)
                put2(block, at + 0x14, rng.getrandbits(16) & (0x1FF if rng.random() < 0.7 else 0xFFFF))
            elif kind in ("notifya", "notifyb"):
                state[4] = refptr()
                at = state[4] - base - BLOCK
                if rng.random() < 0.7:
                    sd, sl = block[at + 2] & 1, (block[at + 2] >> 1) & 0x1F
                    sl = sl % 10
                    block[at + 2] = (block[at + 2] & 0xC1) | (sl << 1)
                    nine = slotval(sd, sl)
                    h = rd2(block, at + 4)
                    put2(block, at + 4, (h & 0x803F) | (nine << 6))
                else:
                    block[at + 2] = (block[at + 2] & 0xC1) | (rng.randrange(0, 10) << 1)
            elif kind == "effectslot":
                state[4] = refptr()
                state[5] = rng.choice([0, 1, 2, 3, rng.getrandbits(32)])
                state[6] = rng.randrange(-2, 9) & 0xFFFFFFFF
                s6 = state[6] - (1 << 32) if state[6] >= 1 << 31 else state[6]
                if rng.random() < 0.3:
                    put2(records, (state[5] & 1) * 0xFAC + 0x30 + s6 * 20, rd2(records, 0) & 0xE000)
                if rng.random() < 0.4:
                    put2(records, (state[5] & 1) * 0xFAC + 0x38 + s6 * 20, 0)
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n == 0, "each callee runs at most once"
                out = before[:]
                for r in (1, *range(2, 16), 24, 25, 32, 33):
                    out[r] = oracle.rng.getrandbits(32)
                if off + T in ZERO_OR_RANDOM and oracle.rng.random() < 0.5:
                    out[2] = 0
                if off + T in ret_value:
                    out[2] = ret_value[off + T]
                return out

            o.compare(base, case, state, regions, controlled)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    o.require_coverage()
