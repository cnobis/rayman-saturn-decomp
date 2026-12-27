"""Separates the code of a program from its data and finds the functions.

It starts at the entry point and at every function in config/symbols*.txt and follows branches, calls, calls through
registers loaded from literals, and switch tables. After that, any pointer whose target decodes as a complete function
adds one. Everything that is never reached is data.

config/split.txt corrects the result. Each line starts with the name of the program:
    text START END     range in which pointers and gaps may add functions
    data START END     not code, whatever points there
    code ADDRESS       a function starts here
    switch ADDRESS N   the switch table at this address has N entries
    file ADDRESS       tools/split.py starts a new piece here
"""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh2  # noqa: E402

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DISC = os.path.join(HERE, "data", "disc")


def programs():
    out = {}
    with open(os.path.join(HERE, "config", "programs.tsv")) as f:
        head = f.readline().rstrip("\n").split("\t")
        for line in f:
            row = dict(zip(head, line.rstrip("\n").split("\t")))
            row["address"] = int(row["address"], 16)
            out[row["name"]] = row
    return out


LISTS = ("symbols.txt", "symbols_cpk.txt")


def symbols():
    """Both lists as {address: (name, kind)}, without the aliases."""
    out = {}
    for name in LISTS:
        with open(os.path.join(HERE, "config", name)) as f:
            out.update({address: (symbol, kind) for symbol, address, kind in entries(f) if kind != "alias"})
    return out


def own_names(program):
    """{name: address} for one program. Names that only the other program has are included, because the shared library
    files mention them."""
    order = LISTS if program == "main" else LISTS[::-1]
    out = {}
    for name in order:
        with open(os.path.join(HERE, "config", name)) as f:
            for symbol, address, _ in entries(f):
                out.setdefault(symbol, address)
    return out


def entries(lines):
    """Parses lines of the form: name = 0xADDRESS; // type:func"""
    for line in lines:
        line = line.strip()
        if not line or line.startswith("//"):
            continue
        name, rest = line.split("=", 1)
        address, _, note = rest.partition(";")
        kind = next((k for k in ("func", "alias") if "type:" + k in note), "data")
        yield name.strip(), int(address, 16), kind


def corrections(name):
    data, code, text, table_counts, files = [], [], [], {}, []
    path = os.path.join(HERE, "config", "split.txt")
    if os.path.exists(path):
        with open(path) as f:
            for line in f:
                words = line.split("#")[0].split()
                if len(words) < 3 or words[0] != name:
                    continue
                if words[1] == "data":
                    data.append((int(words[2], 16), int(words[3], 16)))
                elif words[1] == "code":
                    code.append(int(words[2], 16))
                elif words[1] == "file":
                    files.append(int(words[2], 16))
                elif words[1] == "text":
                    text.append((int(words[2], 16), int(words[3], 16)))
                elif words[1] == "switch":
                    base, count = int(words[2], 16), int(words[3])
                    if count <= 0:
                        raise ValueError(f"{name}: switch at 0x{base:08X} needs a positive entry count")
                    table_counts[base] = count
    return data, code, text, table_counts, files


def destination(text):
    """The number of the register that an instruction writes, or None."""
    last = text.rsplit(",", 1)[-1]
    if last.startswith("r") and last[1:].isdigit():
        return int(last[1:])
    if text.split()[0] in ("dt", "shll", "shal", "shlr", "shar", "rotl", "rotr", "rotcl", "rotcr", "shll2", "shll8",
                           "shll16", "shlr2", "shlr8", "shlr16", "movt"):
        return int(text.split()[1][1:])
    return None


class Program:
    def __init__(self, name):
        row = programs()[name]
        self.name = name
        self.base = row["address"]
        self.data = open(os.path.join(DISC, row["file"]), "rb").read()
        self.end = self.base + len(self.data)
        self.code = {}        # address -> Insn
        self.funcs = set()    # start addresses
        self.literals = {}    # address -> size, 2 or 4
        self.tables = {}      # address of a switch table -> targets
        self.refs = set()     # targets of mova
        self.forced_data, forced_code, self.text, self.table_counts, self.file_starts = corrections(name)
        self.forced_bytes = {at for first, end in self.forced_data for at in range(first, end)}
        self.names = symbols()
        self.read([self.base] + forced_code +
                  [a for a, (_, kind) in self.names.items() if kind == "func" and self.inside(a)])
        self.pointers()

    def inside(self, address):
        return self.base <= address < self.end

    def u16(self, address):
        return struct.unpack_from(">H", self.data, address - self.base)[0]

    def u32(self, address):
        return struct.unpack_from(">I", self.data, address - self.base)[0]

    def is_data(self, address):
        if address in self.forced_bytes:
            return True
        for back in (0, 1, 2, 3):
            size = self.literals.get(address - back)
            if size and back < size:
                return True
        return False

    def walk(self, start, code=None, found=None):
        """Follows all paths from start and returns the functions they call. If code is given, this is a trial that
        stores nothing and returns whether every path decodes up to a return or jump."""
        trial = code is not None
        code = code if trial else self.code
        new = {}
        funcs, literals, tables, refs = set(), {}, {}, set()
        queue = [start]
        ok = True
        while queue:
            pc = queue.pop()
            regs = {}
            last = []
            while True:
                if pc in code or pc in new:
                    break
                if not self.inside(pc) or pc & 1 or self.is_data(pc) or self.literal_at(pc, literals):
                    ok = False
                    break
                insn = sh2.decode(self.u16(pc), pc)
                if insn is None:
                    ok = False
                    break
                new[pc] = insn
                before = regs.get(0)
                table = None
                slot = None
                if insn.delayed:
                    if not self.inside(pc + 2):
                        ok = False
                        break
                    slot = sh2.decode(self.u16(pc + 2), pc + 2)
                    if slot is None or slot.kind in ("branch", "cond", "call", "calls", "jump", "ret"):
                        ok = False
                        break
                    new[pc + 2] = slot
                if insn.kind == "load":
                    if not self.inside(insn.target) or not self.inside(insn.target + insn.size - 1):
                        ok = False
                        break
                    literals[insn.target] = insn.size
                    if insn.size == 4:
                        regs[insn.reg] = (self.u32(insn.target), pc)
                    else:
                        regs.pop(insn.reg, None)
                elif insn.kind == "mova":
                    refs.add(insn.target)
                    regs[0] = (insn.target, pc)
                elif insn.kind == "cond":
                    queue.append(insn.target)
                elif insn.kind == "branch":
                    queue.append(insn.target)
                    if slot.text == "nop" and self.inside(insn.target + 1):
                        jump = sh2.decode(self.u16(insn.target), insn.target)
                        if jump and jump.kind == "jump":
                            table = self.switch(jump, last)
                elif insn.kind == "call":
                    funcs.add(insn.target)
                elif insn.kind == "calls":
                    value = regs.get(insn.reg)
                    if insn.text.startswith("jsr") and value and self.inside(value[0]):
                        funcs.add(value[0])
                elif insn.kind == "jump":
                    table = self.switch(insn, last)
                    if not table:
                        value = regs.get(insn.reg)
                        if insn.text.startswith("jmp") and value and self.inside(value[0]):
                            if self.far_branch(insn, slot, last):
                                queue.append(value[0])
                            else:
                                funcs.add(value[0])
                else:
                    reg = destination(insn.text)
                    if reg is not None:
                        regs.pop(reg, None)
                if table:
                    base, targets = table
                    tables[base] = targets
                    queue.extend(targets)
                if slot is not None:
                    if slot.kind == "load":
                        if not self.inside(slot.target):
                            ok = False
                            break
                        literals[slot.target] = slot.size
                    elif slot.kind == "mova":
                        refs.add(slot.target)
                    # The callee may change r0 to r7.
                    for reg in list(regs):
                        if reg < 8:
                            del regs[reg]
                last = (last + [(pc, insn, before)])[-3:]
                if insn.kind in ("branch", "jump", "ret"):
                    break
                pc += 4 if insn.delayed else 2
        if trial:
            if found is not None:
                found.update(funcs=funcs, new=new)
            return ok
        self.code.update(new)
        self.literals.update(literals)
        self.tables.update(tables)
        self.refs |= refs
        return funcs

    @staticmethod
    def far_branch(insn, slot, last):
        """For a target out of reach of bra, GCC pushes a register, jumps through it and pops it in the delay slot.
        This is a branch within the function."""
        reg = "r%d" % insn.reg
        load = last[-1][1] if last else None
        return (len(last) >= 2 and last[-2][1].text == "mov.l %s,@-r15" % reg
                and load.kind == "load" and load.size == 4 and load.reg == insn.reg
                and slot is not None and slot.text == "mov.l @r15+,%s" % reg)

    def literal_at(self, pc, literals):
        return any(literals.get(pc - back, 0) > back for back in (0, 1, 2, 3))

    def switch(self, insn, last):
        """Recognizes mov.l TABLE,r0 / mov.w @(r0,rX),rX / add rX,r0 / jmp @r0 and returns the table and its targets.
        The entries are 16-bit offsets from the start of the table."""
        if insn.text != "jmp @r0" or len(last) < 2:
            return None
        (_, load, _), (pc, add, value) = last[-2], last[-1]
        if not (load.text.startswith("mov.w @(r0,r") and add.text.startswith("add r") and add.text.endswith(",r0")):
            return None
        if not value or not self.inside(value[0]):
            return None
        base = value[0]
        declared_count = self.table_counts.get(base)
        count = declared_count if declared_count is not None else self.bound(pc)
        targets, nearest, at = [], self.end, base
        while (len(targets) < count if count else at < nearest) and self.inside(at + 1):
            if at != base and (at in self.code or at in self.literals):
                break
            offset = self.u16(at)
            offset -= 0x10000 if offset & 0x8000 else 0
            target = base + offset
            if not self.inside(target) or target & 1:
                break
            targets.append(target)
            if target > base:
                nearest = min(nearest, target)
            at += 2
        if declared_count is not None and len(targets) != declared_count:
            raise ValueError(f"{self.name}: switch at 0x{base:08X} has only {len(targets)} valid targets "
                             f"for its declared {declared_count} entries")
        return (base, targets) if targets else None

    def bound(self, pc):
        """The number of entries of a switch, from the cmp/hi BOUND,INDEX in front of its jump at pc."""
        for back in range(2, 34, 2):
            at = pc - back
            if not self.inside(at):
                return None
            word = self.u16(at)
            if word & 0xF00F != 0x3006:
                continue
            reg = (word >> 4) & 15
            for further in range(2, 26, 2):
                word = self.u16(at - further) if self.inside(at - further) else 0
                if word & 0xFF00 == 0xE000 | reg << 8:
                    return sh2.s8(word & 0xFF) + 1
                if word & 0xFF00 == 0x9000 | reg << 8:
                    return self.u16(at - further + 4 + (word & 0xFF) * 2) + 1
            return None
        return None

    def read(self, starts):
        queue = list(starts)
        while queue:
            start = queue.pop()
            if start in self.funcs or not self.inside(start) or start & 1:
                continue
            self.funcs.add(start)
            queue.extend(self.walk(start))

    def pointers(self):
        """Adds functions that are only reached through pointers, and gaps that start with a prologue. Each new
        function can lead to more, so this repeats until nothing is added."""
        if not self.text:
            return
        while True:
            candidates = set()
            for address, size in self.literals.items():
                if size == 4:
                    candidates.add(self.u32(address))
            for start, end, kind in self.chunks():
                if kind == "data":
                    for address in range((start + 3) & ~3, end - 3, 4):
                        candidates.add(self.u32(address))
                    at = (start + 1) & ~1
                    if self.in_text(at) and at + 1 < end and self.prologue(self.u16(at)):
                        candidates.add(at)
            added = False
            for target in sorted(candidates):
                if not self.in_text(target) or target & 1 or target in self.code:
                    continue
                if self.is_data(target) or target in self.refs or target in self.tables:
                    continue
                found = {}
                if not self.walk(target, code=self.code, found=found) or len(found["new"]) < 2:
                    continue
                self.read([target])
                added = True
            if not added:
                break

    def in_text(self, address):
        return any(a <= address < b for a, b in self.text)

    @staticmethod
    def prologue(word):
        # mov.l rN,@-r15 with r8 to r14, or sts.l pr,@-r15
        saved = (word >> 4) & 15
        return word == 0x4F22 or (word & 0xFF0F == 0x2F06 and 8 <= saved <= 14)

    def chunks(self):
        """The whole program in order as (start, end, kind), one chunk per instruction, literal and table."""
        out = []
        pc = self.base
        table_ends = {base: base + 2 * len(targets) for base, targets in self.tables.items()}
        while pc < self.end:
            if pc in self.code:
                out.append((pc, pc + 2, "code"))
                pc += 2
            elif pc in self.tables:
                out.append((pc, table_ends[pc], "table"))
                pc = table_ends[pc]
            elif pc in self.literals and not any(pc + i in self.code for i in range(self.literals[pc])):
                out.append((pc, pc + self.literals[pc], "literal"))
                pc += self.literals[pc]
            else:
                start = pc
                while pc < self.end and pc not in self.code and pc not in self.tables and pc not in self.literals:
                    pc += 1
                if pc == start:
                    pc += 1
                out.append((start, pc, "data"))
        return out
