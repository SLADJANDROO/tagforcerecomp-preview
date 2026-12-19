"""Seven EU card-id classifiers against original instruction words.

Every 16-bit card id is swept at both module bases (halfword-in-memory variants
read it from a guest block; raw variants take it in argument 0), plus random
32-bit and boundary values for the raw variants, with random live registers and
random surrounding memory. The classifiers call nothing, so any callee reached
would be an assertion failure. No original bytes are embedded here.
"""

import argparse, random, struct, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "common"))
from mips_caller import CallerOracle, STOP
from unicorn.mips_const import UC_CPU_MIPS32_24KF

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--prx", required=True)
p.add_argument("--library", required=True)
p.add_argument("--cases", type=int, default=2048, help="extra random cases per base")
p.add_argument("--only", type=lambda v: int(v, 0))
p.add_argument("--stride", type=int, default=1, help="sweep every Nth id (default: all)")
a = p.parse_args()
T = 0x9E6B800
BLOCK = 0x113000
SP = 0x08810000
M = 0xFFFFFFFF
# (root, original bytes, id source)
ROOTS = [
    (0x9EC72B8, 900, "half"), (0x9F49084, 488, "raw"), (0x9E6E9F4, 368, "raw"),
    (0x9E6E8B4, 320, "raw"), (0x9F482D8, 300, "half"), (0x9F4926C, 284, "raw"),
    (0x9EC76B4, 168, "half"),
]
for root, size, source in ROOTS:
    if a.only and root != a.only:
        continue
    root -= T
    o = CallerOracle(a.prx, a.library, (root, size), set(), set(), native={}, cpu_model=UC_CPU_MIPS32_24KF)
    total = 0
    for base in (0x09E6B800, 0x09000000):
        extra = [0x10000, 0x10001, 0x1000 + 0x10000, 0x80000000, M, M - 1, 0x7FFFFFFF]
        ids = list(range(0, 0x10000, a.stride))
        rng0 = random.Random(root + base)
        if source == "raw":
            ids += extra + [rng0.getrandbits(32) for _ in range(a.cases)]
        else:
            ids += [rng0.getrandbits(16) for _ in range(a.cases)]
        for case, ident in enumerate(ids):
            rng = random.Random(0xCD000000 + root * 13 + case + base)
            state = [rng.getrandbits(32) for _ in range(34)]
            state[0], state[29], state[31] = 0, SP, STOP
            block = bytearray(rng.randbytes(0x100))
            at = 0x40 + 2 * rng.randrange(8)
            if source == "half":
                block[at:at + 2] = struct.pack("<H", ident & 0xFFFF)
                state[4] = base + BLOCK + at
            else:
                state[4] = ident
            regions = [(SP - 128, rng.randbytes(160)), (base + BLOCK, bytes(block))]
            o.compare(base, case, state, regions, None)
            total += 1
    print(hex(root + T), total, "card-id classifier comparisons PASS", flush=True)
    o.require_coverage()
