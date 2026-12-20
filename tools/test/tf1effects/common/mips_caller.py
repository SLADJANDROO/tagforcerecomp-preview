"""Local EU PRX oracle for bounded, independently written caller fixtures.

No instruction bytes are embedded. Shared-library adapters use
native_caller_driver.h. Fixtures supply readable/writable guest regions,
controlled external boundaries and the exact native dependency bodies.
"""

# This harness relies on assertions for validation and required execution calls.
# Optimized Python strips both, so refuse that mode before loading dependencies.
if not __debug__:
    raise RuntimeError("Run differential tests without -O or PYTHONOPTIMIZE.")

import ctypes as ct
import hashlib
import random
import struct
from unicorn import (
    Uc,
    UC_ARCH_MIPS,
    UC_MODE_MIPS32,
    UC_MODE_LITTLE_ENDIAN,
    UC_HOOK_CODE,
    UC_HOOK_INTR,
)
from unicorn.mips_const import (
    UC_MIPS_REG_0,
    UC_MIPS_REG_HI,
    UC_MIPS_REG_LO,
    UC_MIPS_REG_PC,
)

REGISTERS = [UC_MIPS_REG_0 + j for j in range(32)] + [UC_MIPS_REG_HI, UC_MIPS_REG_LO]
CALLBACK = ct.CFUNCTYPE(
    None,
    ct.c_uint32,
    ct.POINTER(ct.c_uint32),
    ct.POINTER(ct.c_uint32),
    ct.POINTER(ct.c_uint32),
)
PRX_SHA256 = "6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91"
STOP = 0x0881F000


class CallerOracle:
    """Compare all GPR/HI/LO, native entries and supplied memory regions.

    Native dependencies run on a separate fresh MIPS CPU when invoked from
    C++, avoiding pending-delay-slot state from prior Unicorn caller runs.
    Dependencies share all declared regions and use the same external fixture.
    Relocation accepts only fixture-declared module-relative LUI targets.
    """

    def __init__(
        self,
        prx,
        library,
        root,
        externals,
        relocated_targets,
        native=None,
        relocation_pairs=None,
        literal_lui=None,
        cpu_model=None,
        prx_sha256=PRX_SHA256,
    ):
        with open(prx, "rb") as source:
            self.data = source.read()
        assert hashlib.sha256(self.data).hexdigest() == prx_sha256
        self.library = ct.CDLL(library)
        self.root = root
        self.externals = set(externals)
        self.native = native or {}
        self.targets = set(relocated_targets)
        self.relocation_pairs = relocation_pairs or {}
        self.literal_lui = literal_lui or {}
        self.cpu_model = cpu_model
        self.visited = {off: set() for off in [root[0], *self.native]}
        self.boundaries = self.externals | set(self.native)
        self.callback_error = None
        self.callback = CALLBACK(self._callback)
        self.library.init(self.callback)
        self.memory = ct.c_void_p.in_dll(self.library, "g_mem").value
        assert self.memory

    def read(self, address, size):
        return (
            ct.string_at(self.memory + address, size)
            if self.cpp
            else bytes(self.cpu.mem_read(address, size))
        )

    def write(self, address, contents):
        if self.cpp:
            ct.memmove(self.memory + address, contents, len(contents))
        else:
            self.cpu.mem_write(address, contents)

    def word(self, address):
        return struct.unpack("<I", self.read(address, 4))[0]

    def store_word(self, address, value):
        self.write(address, struct.pack("<I", value & 0xFFFFFFFF))

    def snapshot(self):
        return tuple(
            self.read(address, len(contents)) for address, contents in self.regions
        )

    def capture(self, off, state):
        self.trace.append((off, tuple(state), self.snapshot()))

    def _callback(self, off, registers, hi, lo):
        try:
            state = list(registers[:32]) + [hi[0], lo[0]]
            if off in self.native:
                before = self.snapshot()
                previous = self.cpu
                self.cpu = self._new_cpu()
                self.cpp = False
                for (address, _), contents in zip(self.regions, before):
                    self.write(address, contents)
                for reg, value in zip(REGISTERS, state):
                    self.cpu.reg_write(reg, value)
                self.cpu.emu_start(self.base + off, state[31], count=20000)
                assert self.cpu.reg_read(UC_MIPS_REG_PC) == state[31]
                result = [self.cpu.reg_read(reg) & 0xFFFFFFFF for reg in REGISTERS]
                after = self.snapshot()
                self.cpu = previous
                self.cpp = True
                for (address, _), contents in zip(self.regions, after):
                    self.write(address, contents)
            else:
                self.capture(off, state)
                result = self.controlled(self, off, state)
            for j in range(32):
                registers[j] = result[j]
            hi[0], lo[0] = result[32:]
        except Exception as error:
            self.callback_error = error

    def _load(self, cpu, off, size):
        words = list(
            struct.unpack(
                "<" + "I" * (size // 4), self.data[96 + off : 96 + off + size]
            )
        )
        relocated = words[:]
        for j, instruction in enumerate(words):
            if instruction >> 26 in (2, 3):
                relocated[j] = (instruction & 0xFC000000) | (
                    ((self.base + ((instruction & 0x3FFFFFF) << 2)) >> 2) & 0x3FFFFFF
                )
            elif instruction >> 26 == 15:
                if (off, j) in self.literal_lui:
                    assert instruction & 65535 == self.literal_lui[(off, j)]
                    continue
                reg = (instruction >> 16) & 31
                candidates = self.relocation_pairs.get(
                    (off, j), range(j + 1, len(words))
                )
                for k in candidates:
                    low = words[k]
                    if (
                        low >> 26 in (9, 32, 35, 36, 37, 40, 41, 43)
                        and (low >> 21) & 31 == reg
                    ):
                        target = ((instruction & 0xFFFF) << 16) + (
                            (low & 0xFFFF) - (0x10000 if low & 0x8000 else 0)
                        )
                        assert target in self.targets, (hex(off), j, hex(target))
                        address = self.base + target
                        relocated[j] = (instruction & 0xFFFF0000) | (
                            (address + 0x8000) >> 16
                        )
                        relocated[k] = (low & 0xFFFF0000) | (address & 0xFFFF)
                        break
                else:
                    raise AssertionError(("unpaired LUI relocation", hex(off), j))
        cpu.mem_write(
            self.base + off, struct.pack("<" + "I" * len(relocated), *relocated)
        )

    def _new_cpu(self):
        cpu = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 | UC_MODE_LITTLE_ENDIAN)
        if self.cpu_model is not None:
            cpu.ctl_set_cpu_model(self.cpu_model)
        cpu.mem_map(0x08800000, 0x20000)
        cpu.mem_map(self.base & ~4095, 0x120000)
        self._load(cpu, *self.root)
        for off, size in self.native.items():
            self._load(cpu, off, size)
        for off in self.externals:
            cpu.mem_write(self.base + off, bytes.fromhex("0800e00300000000"))
        cpu.hook_add(UC_HOOK_CODE, self._hook)
        cpu.hook_add(UC_HOOK_INTR, self._allegrex)
        return cpu

    def _allegrex(self, cpu, interrupt, _):
        """Emulate the PSP CPU's MAX and MIN (SPECIAL funct 0x2C/0x2D, signed), which a MIPS32 model rejects as a reserved
        instruction (exception 20). Anything else stops the run, so the caller's final-PC check fails."""
        pc = self._last_pc
        word = struct.unpack("<I", bytes(cpu.mem_read(pc, 4)))[0]
        if interrupt != 20 or word >> 26 != 0 or (word >> 6) & 31 != 0 or word & 63 not in (0x2C, 0x2D):
            cpu.emu_stop()
            return
        rs, rt, rd = (word >> 21) & 31, (word >> 16) & 31, (word >> 11) & 31
        signed = lambda v: v - (1 << 32) if v & 0x80000000 else v
        a = signed(cpu.reg_read(UC_MIPS_REG_0 + rs) & 0xFFFFFFFF)
        b = signed(cpu.reg_read(UC_MIPS_REG_0 + rt) & 0xFFFFFFFF)
        value = max(a, b) if word & 63 == 0x2C else min(a, b)
        if rd:
            cpu.reg_write(UC_MIPS_REG_0 + rd, value & 0xFFFFFFFF)
        cpu.reg_write(UC_MIPS_REG_PC, pc + 4)

    def _hook(self, cpu, address, length, opaque):
        self._last_pc = address
        off = address - self.base
        for start, size in [self.root, *self.native.items()]:
            if start <= off < start + size:
                self.visited[start].add(off - start)
        if off in self.boundaries:
            state = [cpu.reg_read(reg) & 0xFFFFFFFF for reg in REGISTERS]
            self.capture(off, state)
            if off in self.externals:
                result = self.controlled(self, off, state)
                for reg, value in zip(REGISTERS, result):
                    cpu.reg_write(reg, value)

    def compare(self, base, index, state, regions, controlled):
        """Run one reset fixture in C++ and original MIPS; raise on any difference."""
        self.base, self.index, self.regions, self.controlled = (
            base,
            index,
            regions,
            controlled,
        )
        self.cpu = self._new_cpu()
        results = []
        for self.cpp in (True, False):
            self.rng = random.Random(index)
            self.counts = {}
            self.trace = []
            for address, contents in regions:
                self.write(address, contents)
            if self.cpp:
                registers = (ct.c_uint32 * 34)(*state)
                assert self.library.run(self.root[0], base, registers) == 0
                assert self.callback_error is None, self.callback_error
                result = tuple(registers)
            else:
                for reg, value in zip(REGISTERS, state):
                    self.cpu.reg_write(reg, value)
                self.cpu.emu_start(base + self.root[0], STOP, count=20000)
                assert self.cpu.reg_read(UC_MIPS_REG_PC) == STOP
                result = tuple(self.cpu.reg_read(reg) & 0xFFFFFFFF for reg in REGISTERS)
            results.append((result, self.trace[:], self.snapshot()))
        expected, actual = results
        assert expected[0] == actual[0], (
            hex(base),
            index,
            "registers",
            [
                (j, hex(a), hex(b))
                for j, (a, b) in enumerate(zip(expected[0], actual[0]))
                if a != b
            ],
        )
        assert expected[1] == actual[1], (
            hex(base),
            index,
            "boundary trace",
            next(
                (
                    (
                        j,
                        hex(a[0]),
                        hex(b[0]),
                        [
                            (k, hex(v), hex(w))
                            for k, (v, w) in enumerate(zip(a[1], b[1]))
                            if v != w
                        ],
                    )
                    for j, (a, b) in enumerate(zip(expected[1], actual[1]))
                    if a != b
                ),
                "call count",
            ),
        )
        assert expected[2] == actual[2], (hex(base), index, "memory regions")

    def require_coverage(self, unreachable=()):
        """Report every supplied body, including exact missing dependency offsets.

        ``unreachable`` lists root offsets the caller has shown to be statically
        unreachable (no branch targets them and the preceding instruction ends the
        flow); they are printed and tolerated, anything else missing still fails."""
        for off, size in [self.root, *self.native.items()]:
            visited = self.visited[off]
            missing = set(range(0, size, 4)) - visited
            print(
                hex(off),
                len(visited),
                "of",
                size // 4,
                "instruction offsets; missing",
                [hex(v) for v in sorted(missing)],
                flush=True,
            )
            # Native dependencies may deliberately have out-of-domain branches;
            # report them without implying complete semantic coverage.
            if off == self.root[0]:
                assert missing <= set(unreachable), sorted(missing - set(unreachable))
