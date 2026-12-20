"""Ten EU duel leaf routines (table scans, effect-list walks, a text-line reader, a flag writer and a record appender)
against the original instruction words.

Arguments and every table the routines read are random guest memory steered to both sides of each branch: the chain
records, the sorted table, the hand, effect lists linked by increasing indices (so each walk ends), text buffers and
the record log. The routines call no other function. All registers, HI/LO and every supplied memory region are
compared at exit. No original bytes are embedded here.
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
# (root, bytes, relocated targets, kind)
ROOTS = [
    (0x9ECF788, 88, {CHAIN_COUNT, CHAIN}, "chain"),
    (0x9F4645C, 88, {RECORDS}, "count"),
    (0x9EB18A8, 92, set(), "line"),
    (0x9F65940, 116, {SORTED}, "sorted"),
    (0x9F45F74, 120, {RECORDS + 0x3A, RECORDS}, "kind13"),
    (0x9E724FC, 132, {HANDIDS, RECORDS}, "hand"),
    (0x9F46A50, 132, {RECORDS + 0x3A, RECORDS}, "sum"),
    (0x9F43844, 148, {RECORDS + 0x40}, "bit"),
    (0x9F38FD8, 152, {LOGCOUNT, LOG, LOG + 2, LOG + 4, LOG + 6}, "log"),
    (0x9F4DD80, 168, {RECORDS}, "zones"),
]


def put(buf, off, v, n=4):
    buf[off:off + n] = (v & ((1 << (8 * n)) - 1)).to_bytes(n, "little")


def get(buf, off, n=2):
    return int.from_bytes(buf[off:off + n], "little")


def build_list(rng, recs, kinds, codes):
    """Write an effect list of increasing indices; return its head index (0 for empty)."""
    n = rng.choice([0, 1, 1, 2, 3, 4, 6])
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
    o = CallerOracle(a.prx, a.library, (root, size), set(), targets, native={}, literal_lui=None, relocation_pairs=None, cpu_model=UC_CPU_MIPS32_24KF)
    for base in (0x09E6B800, 0x09000000):
        for case in range(a.cases):
            rng = random.Random(0xFF000000 + root * 3 + case)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            hand = bytearray(rng.randbytes(0x300))      # 0x10AA00..
            srt = bytearray(rng.randbytes(0x400))       # 0x10BC00..
            chain = bytearray(rng.randbytes(0x600))     # 0x10C900..
            log = bytearray(rng.randbytes(0x820))       # 0x10D0C0..
            recs = bytearray(rng.randbytes(0x3100))     # RECORDS-0x100 .. is shifted below
            recs = bytearray(rng.randbytes(0x100)) + bytearray(rng.randbytes(0x3000))
            block = bytearray(rng.randbytes(0x400))
            R = 0x100  # offset of RECORDS inside recs
            player = rng.choice([0, 1, rng.getrandbits(32)])
            slot = rng.choice([0, 1, 4, 5, 9, 10, rng.randrange(0, 11), rng.randrange(0, 11)])
            slot_at = R + (player & 1) * 0xFAC + 0x30 + 20 * slot
            if kind == "chain":
                count = rng.choice([0, 1, 2, rng.randrange(0, 20), rng.randrange(0, 48)])
                put(chain, CHAIN_COUNT - 0x10C900, count)
                want = rng.getrandbits(9)
                for i in range(48):
                    h = get(chain, CHAIN - 0x10C900 + 24 * i + 4)
                    if rng.random() < 0.15:
                        h = (h & ~(0x1FF << 6)) | (want << 6)
                    put(chain, CHAIN - 0x10C900 + 24 * i + 4, h, 2)
                state[4] = rng.choice([want, want, rng.getrandbits(9), rng.getrandbits(32), want | 0x200])
            elif kind in ("count", "kind13", "sum"):
                kinds = [0, 1, 2, 3, 4, 5, 6, 7, 0xD, 0xD, 0xA, 0xF]
                codes = [0x1111, 0x2222, 0x3333]
                if kind == "count":
                    head = build_list(rng, recs, kinds, codes)
                    state[4] = head
                    state[5] = rng.choice(codes + [rng.getrandbits(16), rng.getrandbits(32)])
                    state[6] = rng.choice([0, 1, 2, 5, 6, 0xD, rng.getrandbits(4), rng.getrandbits(32)])
                else:
                    head = build_list(rng, recs, kinds, codes)
                    put(recs, slot_at + 0xA, head, 2)
                    state[4], state[5] = player, slot
                    if kind == "sum":
                        state[6] = rng.choice(codes + [rng.getrandbits(16), rng.getrandbits(32)])
            elif kind == "line":
                cap = rng.choice([0, 1, 2, rng.randrange(1, 12), rng.randrange(1, 40), 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF])
                text = base + BLOCK + 0x200
                state[4], state[5], state[6] = base + BLOCK + 0x100, cap, base + BLOCK + 0x10
                put(block, 0x10, text + rng.choice([0, 0, 3]))
                for i in range(0x100, 0x200):
                    block[i] = rng.getrandbits(8)
                for i in range(0x200, 0x300):
                    block[i] = rng.choice([0x41, 0x42, 0x61, 0x7F, 0x80, 0xFF, 0x0A, 0x0A, 0x20])
                for i in range(rng.choice([2, 5, 9, 20, 0x80, 0x8F]), 0x300):
                    pass
                end = rng.choice([1, 3, 6, 10, 25, 70, 0xA0])
                block[0x200 + end] = 0
                put(block, 0x18, 0)
            elif kind == "sorted":
                row = rng.randrange(0, 41)
                key = get(srt, SORTED - 0x10BC00 + 24 * row) & 0x3FF
                state[4] = rng.choice([key, key, key | (rng.getrandbits(6) << 10), rng.getrandbits(10), rng.getrandbits(32)])
                # make the table ascending most of the time so the search ends in both ways
                if rng.random() < 0.8:
                    keys = sorted(rng.sample(range(0, 0x400), 41))
                    for i, k in enumerate(keys):
                        h = get(srt, SORTED - 0x10BC00 + 24 * i)
                        put(srt, SORTED - 0x10BC00 + 24 * i, (h & ~0x3FF) | k, 2)
                    state[4] = rng.choice([keys[rng.randrange(0, 41)], rng.getrandbits(10), keys[0], keys[40], rng.getrandbits(32)])
            elif kind == "hand":
                n = rng.choice([0, 1, 2, 5, rng.randrange(0, 12)])
                rec = R + (player & 1) * 0xFAC
                put(recs, rec + 0xC, n)
                ids = [get(hand, HANDIDS - 0x10AA00 + 2 * j) for j in range(25)]
                for i in range(n):
                    v = rng.getrandbits(16)
                    if rng.random() < 0.3:
                        v = (v & 0xE000) | (rng.choice(ids) & 0x1FFF)
                    put(recs, rec + 0x120 + 4 * i, v, 2)
                if rng.random() < 0.1:
                    put(recs, rec + 0xC, rng.choice([0x20, 0x30]))
                state[4] = player
            elif kind == "bit":
                state[4], state[5] = player, slot
                state[6] = rng.choice([0, 1, 7, 31, 32, 33, rng.getrandbits(32)])
                state[7] = rng.choice([0, 1, 2, rng.getrandbits(32)])
            elif kind == "log":
                put(log, LOGCOUNT - 0x10D0C0, rng.choice([0, 1, 2, 0x10, 0xFE, 0xFF, 0x100, 0x101, rng.randrange(0, 0x100), rng.getrandbits(32)]))
            elif kind == "zones":
                state[4] = player
                state[5] = rng.choice([0, 1, rng.getrandbits(32)])
                state[6] = rng.choice([0, 1, rng.getrandbits(32)])
                rec = R + (player & 1) * 0xFAC
                for z in range(5):
                    s = rec + 0x30 + 20 * z
                    if rng.random() < 0.3:
                        put(recs, s, rng.getrandbits(16) & 0xE000, 2)
                    if rng.random() < 0.4:
                        put(recs, s + 6, 0, 2)
                    if rng.random() < 0.4:
                        put(recs, s + 8, 0, 2)
            regions = [(SP - 128, rng.randbytes(160)), (base + 0x10AA00, bytes(hand)), (base + 0x10BC00, bytes(srt)),
                       (base + 0x10C900, bytes(chain)), (base + 0x10D0C0, bytes(log)), (base + RECORDS - 0x100, bytes(recs)),
                       (base + BLOCK, bytes(block))]
            o.compare(base, case, state, regions, lambda *args: None)
    print(hex(root + T), a.cases * 2, kind, "comparisons PASS", flush=True)
    # Sorted lookup: the two instructions that round a negative `low + high` are never reached (both bounds stay >= -1
    # with low >= 0 whenever the loop body runs).
    o.require_coverage(unreachable=(32, 36) if kind == "sorted" else ())
