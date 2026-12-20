"""Ten EU duel routines (card-id classifiers, chain-table scans and effect-list walks over source tags) against the
original instruction words.

Arguments and every table the routines read are random guest memory steered to both sides of each branch: field slots,
effect lists linked by increasing indices (so each walk ends), the two chain tables and the target-override state. The
routines call no other function. All registers, HI/LO and every supplied memory region are compared at exit. No
original bytes are embedded here.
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
CHAIN, CHAIN_COUNT, SORTED, HANDIDS, LOGCOUNT, LOG = 0x10C9E0, 0x10CE70, 0x10BC8C, 0x10AAF0, 0x10D8C8, 0x10D0C8
BLOCK = 0x113000
ENTRIES = RECORDS + 0x276C
SPECIAL = 0x10C5A0
IDS_AMOUNT = [0x1692, 0x1691, 0x1690, 0x168F, 0x168E, 0x168D, 0x168C, 0x1639, 0x151A, 0x13F9, 0x13F4, 0x1360, 0x134A, 0x1381]
IDS_GROUP = [0x16E4, 0x16CB, 0x16C9, 0x18B4, 0x16C8, 0x16C7, 0x16C5, 0x1487, 0x1486, 0x1485, 0x1484, 0x19CA, 0x16C6, 0x1483, 0x1466]
IDS_FLAGS = [0x1969, 0x1968, 0x1966, 0x1965, 0x1B2A, 0x1AAA, 0x19FE, 0x197F, 0x17C5, 0x13E3, 0x12A2, 0x1946, 0x16F9, 0x14A5,
             0x1799, 0x1794, 0x1793, 0x1655, 0x1653, 0x11BC, 0x1175]
# A `lui` in a branch delay slot pairs with the load of the branch target, not the next one in address order.
RELOCATION_PAIRS = {0x9F45C28: {(0x9F45C28 - T, 27): [36]}}
# (root, bytes, relocated targets, kind)
ROOTS = [
    (0x9F4A608, 176, {RECORDS}, "slotvalue"),
    (0x9F4DA90, 196, {RECORDS, 0x110444, SPECIAL, SPECIAL + 4, 0x10C664, 0x10C678}, "overrides"),
    (0x9F2449C, 240, {0x10CE60, 0x10CE70, CHAIN}, "chainref"),
    (0x9F45194, 200, {RECORDS}, "retag"),
    (0x9F4590C, 208, {RECORDS, RECORDS + 0x3A}, "tagged"),
    (0x9F45C28, 212, {SPECIAL, SPECIAL + 4, 0x10C5BC, 0x10C5C0, RECORDS}, "override"),
    (0x9F450D8, 188, {RECORDS}, "ekind"),
    (0x9EABC4C, 180, set(), "amount"),
    (0x9E8E568, 212, set(), "group"),
    (0x9E6F1E0, 324, set(), "flags"),
]


def put(buf, off, v, n=4):
    buf[off:off + n] = (v & ((1 << (8 * n)) - 1)).to_bytes(n, "little")


def get(buf, off, n=2):
    return int.from_bytes(buf[off:off + n], "little")


def build_list(rng, recs, kinds, codes):
    """Write an effect list of increasing indices; return its head index (0 for empty)."""
    n = rng.choice([0, 1, 1, 2, 3, 4])
    if n == 0:
        return 0
    idx = sorted(rng.sample(range(1, 0x70), n))
    for k, i in enumerate(idx):
        at = 0x100 + ENTRIES - RECORDS + 8 * i
        put(recs, at, rng.choice(codes) if rng.random() < 0.8 else rng.getrandbits(16), 2)
        recs[at + 2] = (rng.getrandbits(4) << 4) | rng.choice(kinds)
        recs[at + 3] = rng.getrandbits(8)
        put(recs, at + 4, rng.getrandbits(16), 2)
        put(recs, at + 6, idx[k + 1] if k + 1 < n else 0, 2)
    return idx[0]


for root, size, targets, kind in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), set(), targets, native={}, literal_lui=None, relocation_pairs=RELOCATION_PAIRS.get(root + T), cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFF000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            special = bytearray(rng.randbytes(0x200))   # 0x10C500..
            chain = bytearray(rng.randbytes(0x600))     # 0x10C900..
            recs = bytearray(rng.randbytes(0x100)) + bytearray(rng.randbytes(0x3000))
            R = 0x100
            kinds_all = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0xA, 0xB, 0xD, 0xF]
            codes = [0x0100, 0x0101, 0x0A00, 0x0A01, 0x0503, 0x1111]
            tag = rng.choice(codes)
            if kind == "slotvalue":
                if rng.random() < 0.3:
                    for pl in (0, 1):
                        for z in range(11):
                            if rng.random() < 0.4:
                                put(recs, R + pl * 0xFAC + 0x30 + 20 * z, 0, 2)
                pl, z = rng.randrange(0, 2), rng.randrange(0, 11)
                s = R + pl * 0xFAC + 0x30 + 20 * z
                value = ((recs[s + 1] >> 5) & 1) + 2 * ((get(recs, s + 2) >> 6) & 0xFF)
                state[4] = rng.choice([value, value, rng.getrandbits(9), rng.getrandbits(32), value | 0x200])
            elif kind == "overrides":
                state[4] = rng.choice([0, 1, 2, rng.getrandbits(32)])
                put(recs, 0x110444 - RECORDS + R, rng.choice([0, 1, 1, 2, 3, rng.getrandbits(32)]))
                for off, w in ((0, 4), (4, 4)):
                    put(special, SPECIAL - 0x10C500 + off, rng.choice([state[4], state[4], rng.getrandbits(32), 0, 1]))
                put(special, 0x10C664 - 0x10C500, rng.choice([0, 0x2000, rng.getrandbits(16)]), 2)
                put(special, 0x10C678 - 0x10C500, rng.choice([0, 0x2000, rng.getrandbits(16)]), 2)
                for pl in (0, 1):
                    for z in range(11):
                        if rng.random() < 0.4:
                            put(recs, R + pl * 0xFAC + 0x30 + 20 * z, rng.choice([0, 0x2000, 0xE000]), 2)
            elif kind == "chainref":
                put(chain, 0x10CE60 - 0x10C900, rng.choice([0, 1, 2, rng.randrange(0, 16), 0xFFFFFFFF, 0x80000000]))
                put(chain, 0x10CE70 - 0x10C900, rng.choice([0, 1, 2, rng.randrange(0, 48)]))
                owner, slot, value = rng.randrange(0, 2), rng.randrange(0, 11), rng.getrandbits(9)
                for base_off, n in ((0x10CCE0, 16), (CHAIN, 48)):
                    for i in range(n):
                        at = base_off - 0x10C900 + 24 * i
                        if rng.random() < 0.2:
                            chain[at + 2] = (chain[at + 2] & ~0x3F) | (slot << 1) | owner
                            put(chain, at + 4, (get(chain, at + 4) & ~(0x1FF << 6)) | (value << 6), 2)
                state[4] = rng.choice([owner, owner, rng.getrandbits(32)])
                state[5] = rng.choice([slot, slot, rng.getrandbits(32)])
                state[6] = rng.choice([value, value, rng.getrandbits(32)])
                if rng.random() < 0.15:
                    put(chain, 0x10CE60 - 0x10C900, 0xFFFFFFFF)
            elif kind in ("retag", "tagged"):
                for pl in (0, 1):
                    for z in range(11):
                        s = R + pl * 0xFAC + 0x30 + 20 * z
                        if rng.random() < 0.15:
                            put(recs, s, 0, 2)
                        put(recs, s + 0xA, build_list(rng, recs, kinds_all, codes) if rng.random() < 0.6 else 0, 2)
                if kind == "retag":
                    state[4] = rng.choice([tag, tag | (rng.getrandbits(16) << 16), rng.getrandbits(32)])
                    state[5] = rng.getrandbits(32)
                else:
                    state[4], state[5] = tag & 0xFF, tag >> 8
                    state[6], state[7] = rng.choice([0, 1, rng.getrandbits(32)]), rng.choice([0, 1, 5, 10, rng.randrange(0, 11)])
                    if rng.random() < 0.15:
                        state[4] = rng.getrandbits(32)
            elif kind == "override":
                put(special, 0x10C66E - 0x10C500, build_list(rng, recs, kinds_all, codes), 2)
                put(special, 0x10C682 - 0x10C500, build_list(rng, recs, kinds_all, codes), 2)
                state[4], state[5] = tag & 0xFF, tag >> 8
                if rng.random() < 0.15:
                    state[4] = rng.getrandbits(32)
            elif kind == "ekind":
                idx = rng.randrange(1, 0x70)
                state[6] = idx
                state[7] = rng.choice([0, 1, 3, 5, 6, 7, 0xF, 0x10, rng.getrandbits(32), rng.getrandbits(4)])
                state[8] = rng.getrandbits(32)
                at = R + ENTRIES - RECORDS + 8 * idx
                recs[at + 2] = (rng.getrandbits(4) << 4) | rng.choice(kinds_all)
                put(recs, at, rng.choice([0x0100, 0x0A01, rng.getrandbits(16)]) if rng.random() < 0.7 else rng.getrandbits(16), 2)
                if rng.random() < 0.3:
                    put(recs, at, rng.randrange(0, 2) | (rng.randrange(0, 11) << 8), 2)
            elif kind == "amount":
                state[4] = rng.choice(IDS_AMOUNT + [rng.getrandbits(13), rng.getrandbits(32)])
            elif kind == "group":
                state[4] = rng.choice(IDS_GROUP + [rng.getrandbits(13), rng.getrandbits(32)])
            elif kind == "flags":
                state[4] = rng.choice(IDS_FLAGS + [rng.getrandbits(13), rng.getrandbits(32)])
                state[5] = rng.choice([0, 0, 1, rng.getrandbits(32)])
                state[6] = rng.choice([0, 1, rng.getrandbits(32)])
            regions = [(SP - 128, rng.randbytes(160)), (base + 0x10C500, bytes(special)), (base + 0x10C900, bytes(chain)),
                       (base + RECORDS - 0x100, bytes(recs))]
            o.compare(base, case, state, regions, lambda *args: None)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    # 09E6F1E0: the last `move v0, zero` follows an unconditional branch and no branch targets it.
    o.require_coverage(unreachable=(312,) if kind == "flags" else ())
