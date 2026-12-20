"""Ten EU slot card gates against original instruction words.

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
    (0x9F5FC60, 188, {0x9F360C8}, {RECORDS, RECORDS + 0x38}, "live"),
    (0x9F60D04, 188, {0x9F35E08}, {RECORDS, RECORDS + 0x38}, "live"),
    (0x9F6171C, 188, {0x9F30A80}, {RECORDS, RECORDS + 0x38}, "live"),
    (0x9F034C4, 188, {0x9F2BCEC, 0x9EE54E4}, {RECORDS + 0x100, RECORDS}, "chain"),
    (0x9EF14D8, 192, {0x9F2CCB4}, {RECORDS, RECORDS + 0x38}, "live"),
    (0x9EF3DFC, 192, {0x9F28B88}, {RECORDS}, "delayed"),
    (0x9F0A380, 192, {0x9F3592C, 0x9EE56A0}, {RECORDS}, "kindfive"),
    (0x9F10AC4, 192, {0x9E7E988, 0x9F0FA40}, {RECORDS, TABLE + 0x88}, "forward"),
    (0x9ED61F4, 192, {0x9ED2FA4}, {RECORDS + 0xC, RECORDS + 0x10}, "rank"),
    (0x9F43FB8, 192, {0x9F43F00, 0x9F67950}, {RECORDS}, "flags"),
]
ZERO_OR_RANDOM = {0x9F43F00, 0x9F67950}
for root, size, callees, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), {c - T for c in callees}, targets, native={}, literal_lui=None, relocation_pairs=None, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFF000000 + root * 3 + case)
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
            def signed(v):
                return v - (1 << 32) if v >= 1 << 31 else v
            tbl = bytearray(rng.randbytes(0x200))
            t2 = bytearray(rng.randbytes(0x200))
            ret_value = {}
            def setkind(at, k):
                hw = rd2(block, at + 2)
                put2(block, at + 2, (hw & ~0xFC0) | (k << 6))
            def slotid(side, slot, zero=0.3, special=None):
                at = (side & 1) * 0xFAC + 0x30 + slot * 20
                if rng.random() < zero:
                    put2(records, at, 0)
                elif special is not None and rng.random() < 0.4:
                    put2(records, at, special)
            t3 = bytearray(rng.randbytes(0x100))
            if kind in ("live", "delayed", "kindfive", "forward"):
                state[4] = refptr()
                at = state[4] - base - BLOCK
                owner = block[at + 2] & 1
                slot = (block[at + 2] >> 1) & 0x1F
                if rng.random() < 0.7:
                    v = slotval(owner, slot)
                    put2(block, at + 4, (rd2(block, at + 4) & ~(0x1FF << 6)) | (v << 6))
                put2(records, owner * 0xFAC + 0x38 + slot * 20, 0 if rng.random() < 0.3 else rng.getrandbits(16))
                if kind == "delayed":
                    block[at + 4] = (block[at + 4] & ~4) | (0 if rng.random() < 0.7 else 4)
                    put2(block, at + 8, 0 if rng.random() < 0.3 else rng.getrandbits(16))
                if kind == "kindfive":
                    setkind(at, rng.choice([5, 5, 5, rng.getrandbits(6)]))
                if kind == "forward":
                    for pl in (0, 1):
                        put(table, 0x88 + 4 * pl, rng.choice([1, 1, 0, 2, rng.getrandbits(32)]))
            elif kind == "chain":
                state[4] = refptr()
                state[5] = refptr()
                at = state[4] - base - BLOCK
                block[at + 4] = (block[at + 4] & ~4) | (0 if rng.random() < 0.6 else 4)
                owner = block[at + 2] & 1
                put2(records, owner * 0xFAC + 0x100, 0 if rng.random() < 0.3 else rng.getrandbits(16))
                put2(records, owner * 0xFAC + 0xF8, rng.choice([0x175E, 0x175E, 0x375E, rng.getrandbits(16)]))
            elif kind == "rank":
                state[4] = refptr()
                for pl in (0, 1):
                    put(records, pl * 0xFAC + 0xC, rng.choice([0, 5, 6, 7, rng.getrandbits(32), rng.getrandbits(4)]))
                    put(records, pl * 0xFAC + 0x10, rng.choice([0, 1, 2, 3, 4, 5, rng.getrandbits(32), rng.getrandbits(3)]))
                ret_value[0x9ED2FA4] = rng.choice([0, 1, 2, 3, 4, 0xFFFFFFFF, 0x80000000, 5])
            elif kind == "flags":
                state[4] = rng.randrange(0, 0x40)
                ret_value[0x9F43F00] = rng.choice([0, 1, 2, 4, 8, 6, 10, 12, 14, rng.getrandbits(4), rng.getrandbits(32)])
            regions = [(SP - 128, rng.randbytes(160)), (base + TABLE, bytes(table)), (base + GLOBALS, bytes(glob)),
                       (base + RECORDS - 0x100, rng.randbytes(0x100)), (base + RECORDS, bytes(records)), (base + BLOCK, bytes(block)), (base + 0x10AF00, bytes(tbl)), (base + 0x10D800, bytes(t2)), (base + 0x110400, bytes(t3))]

            def controlled(oracle, off, before):
                n = oracle.counts.get(off, 0)
                oracle.counts[off] = n + 1
                assert n < 2, "each callee runs at most twice"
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
