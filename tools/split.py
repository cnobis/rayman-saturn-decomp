"""Disassembles the programs into one file per function, and writes the linker scripts and make rules.

usage: python3 -I tools/split.py [NAME...]    writes build/asm/NAME/, build/saturn/NAME.ld and build/saturn/NAME.mk

A function's file starts with the strings and tables that GCC put in front of it. In the ranges of config/units.tsv the
build uses the compiled C instead, which can include single files by INCLUDE_ASM.

Labels have the leading underscore of C names. L_ADDRESS is a place inside a function that another file refers to, and
.L_ADDRESS is local to its file.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program as programs  # noqa: E402
import sh2  # noqa: E402

HERE = programs.HERE
OUT = os.path.join(HERE, "build", "asm")
SATURN = os.path.join(HERE, "build", "saturn")
# Outside the text ranges, a run of data at least this long gets its own file.
OWN_FILE = 256
ADDRESSED = re.compile(r"\b(func|D)_([0-9A-F]{8})\b")


def put(path, text):
    """Leaves an unchanged file alone, so that make doesn't rebuild what depends on it."""
    if os.path.exists(path):
        with open(path) as f:
            if f.read() == text:
                return
    with open(path, "w") as f:
        f.write(text)


def flags_at(name, address):
    unit = next((u for u in units_of(name) if u["start"] <= address < u["end"]), None)
    return (unit["flags"] if unit else "") or "-O2 -m2"


def units_of(name):
    out = []
    with open(os.path.join(HERE, "config", "units.tsv")) as f:
        head = f.readline().rstrip("\n").split("\t")
        for line in f:
            row = dict(zip(head, line.rstrip("\n").split("\t")))
            if row["program"] == name:
                out.append({"start": int(row["start"], 16), "end": int(row["end"], 16), "source": row["source"],
                            "flags": row.get("flags", "")})
    return sorted(out, key=lambda u: u["start"])


class Split:
    def __init__(self, program):
        self.p = p = program
        self.units = units_of(p.name)
        self.chunks = p.chunks()
        self.kind_at = {}
        for start, end, kind in self.chunks:
            self.kind_at[start] = (end, kind)
        self.files = self.cut()
        self.file_of = {}
        for index, (start, end, _) in enumerate(self.files):
            self.file_of[start] = index
        self.starts = [start for start, _, _ in self.files]
        self.refs = {}   # address -> indexes of the files that refer to it
        self.collect()

    def cut(self):
        """Returns (start, end, name) for each file. A file starts with the data in front of its function, unless a
        unit starts at the function itself."""
        p = self.p
        bounds = set()
        unit_starts = {unit["start"] for unit in self.units}
        previous = None
        for start, end, kind in self.chunks:
            if kind == "data" and not p.in_text(start) and end - start >= OWN_FILE:
                bounds.add(start)
                bounds.add(end)
            if start in p.funcs:
                at = start
                if previous and previous[2] == "data" and previous[1] == start and p.in_text(start):
                    at = previous[0]
                    # The data may begin with padding that belongs to the unit before.
                    bounds.update(s for s in unit_starts if at < s < start)
                bounds.add(at)
                if start in unit_starts:
                    bounds.add(start)
            previous = (start, end, kind)
        for start in p.file_starts:
            if start not in self.kind_at and not self.in_data(start):
                raise SystemExit(f"split: 0x{start:08X} in config/split.txt is inside an instruction or literal")
            bounds.add(start)
        bounds.add(p.base)
        bounds.discard(p.end)
        bounds = sorted(bounds)
        files = []
        for index, start in enumerate(bounds):
            end = bounds[index + 1] if index + 1 < len(bounds) else p.end
            func = next((a for a in sorted(p.funcs) if start <= a < end), None) if any(
                start <= a < end for a in p.funcs) else None
            name = self.name(start if func is None else func)
            files.append((start, end, name or f"{'L' if start in p.file_starts else 'D'}_{start:08X}"))
        return files

    def name(self, address):
        if address in self.p.names:
            return self.p.names[address][0]
        if address in self.p.funcs:
            return f"func_{address:08X}"
        return None

    def file_index(self, address):
        low, high = 0, len(self.starts) - 1
        while low < high:
            mid = (low + high + 1) // 2
            if self.starts[mid] <= address:
                low = mid
            else:
                high = mid - 1
        return low

    def nameable(self, address):
        p = self.p
        if not p.inside(address):
            return False
        if address in p.code or address in p.literals or address in p.tables:
            return not self.covered(address)
        return self.in_data(address)

    def covered(self, address):
        # Inside a literal, but not at its start
        p = self.p
        for back in (1, 2, 3):
            if p.literals.get(address - back, 0) > back and address - back not in p.code:
                return True
        return False

    def in_data(self, address):
        low, high = 0, len(self.chunks) - 1
        while low < high:
            mid = (low + high + 1) // 2
            if self.chunks[mid][0] <= address:
                low = mid
            else:
                high = mid - 1
        start, end, kind = self.chunks[low]
        return kind == "data" and start <= address < end

    def note(self, source, target):
        if self.nameable(target):
            self.refs.setdefault(target, set()).add(self.file_index(source))
            return True
        return False

    def collect(self):
        p = self.p
        for pc, insn in p.code.items():
            if insn.target is not None:
                self.note(pc, insn.target)
        for address, size in p.literals.items():
            if size == 4 and address not in p.code:
                self.note(address, p.u32(address))
        for base, targets in p.tables.items():
            self.note(base, base)
            for target in targets:
                self.note(base, target)

    def label(self, address, source):
        """The label that the file at source uses for an address, or None if there can't be one."""
        if address not in self.refs:
            return None
        name = self.name(address)
        if name:
            return "_" + name
        p = self.p
        if address in p.code or address in p.literals or address in p.tables:
            users = self.refs[address]
            home = self.file_index(address)
            return f".L_{address:08X}" if users == {home} else f"_L_{address:08X}"
        return f"_D_{address:08X}"

    def write(self):
        p = self.p
        folder = os.path.join(OUT, p.name)
        os.makedirs(folder, exist_ok=True)
        os.makedirs(SATURN, exist_ok=True)
        kept = set()
        for start, end, name in self.files:
            kept.add(name + ".s")
            put(os.path.join(folder, name + ".s"), "\n".join(self.lines(start, end)) + "\n")
        for old in set(os.listdir(folder)) - kept:
            os.remove(os.path.join(folder, old))

        # The C units in address order. glue combines the pieces between two of them into one object.
        units = sorted(self.units, key=lambda u: u["start"])
        objects, rules, at, part = [], [], 0, 0
        starts = {start: index for index, (start, _, _) in enumerate(self.files)}

        def glue(first, last):
            nonlocal part
            if first == last:
                return
            names = [name for _, _, name in self.files[first:last]]
            path = f"build/asm/{p.name}.{part}.s"
            put(os.path.join(HERE, path), "\t.section .text\n" + "".join(
                f'\t.include "build/asm/{p.name}/{name}.s"\n' for name in names))
            objects.append(f"build/saturn/{p.name}.{part}.o")
            rules.append(f"{objects[-1]}: " + " ".join(f"build/asm/{p.name}/{name}.s" for name in names))
            part += 1

        for unit in units:
            if unit["start"] not in starts or (unit["end"] not in starts and unit["end"] != p.end):
                near = sorted(starts, key=lambda s: abs(s - unit["start"]))[:2]
                raise SystemExit(f"split: {unit['source']} must start and end where a file of the split starts, "
                                 f"such as 0x{near[0]:08X}")
            if unit["start"] & 3:
                raise SystemExit(f"split: {unit['source']} must start at a multiple of four")
            first = starts[unit["start"]]
            last = starts.get(unit["end"], len(self.files))
            glue(at, first)
            stem = os.path.splitext(unit["source"])[0]
            stem = f"{p.name}/{stem}"
            objects.append(f"build/saturn/{stem}.o")
            rules.append(f"{objects[-1]}: " + " ".join(
                f"build/asm/{p.name}/{name}.s" for _, _, name in self.files[first:last]))
            if unit["flags"]:
                rules.append(f"build/saturn/{stem}.s: CC1FLAGS := {unit['flags']}")
            # The original objects were padded to a multiple of four. A unit that ends two bytes past one shares its
            # last word with the assembly behind it and must not be padded.
            if unit["end"] % 4 == 0:
                rules.append(f"build/saturn/{stem}.s: SATURN_END_ALIGN := 1")
            # A dependency on this file recompiles the unit when its options or its end change.
            options = f"build/saturn/options/{stem}.txt"
            os.makedirs(os.path.dirname(os.path.join(HERE, options)), exist_ok=True)
            put(os.path.join(HERE, options), f"{unit['flags']}\n{unit['end'] % 4 == 0}\n")
            rules.append(f"build/saturn/{stem}.s: {options}")
            at = last
        glue(at, len(self.files))
        for old in os.listdir(OUT):
            if old.startswith(p.name + ".") and old.endswith(".s") and f"build/saturn/{old[:-2]}.o" not in objects:
                os.remove(os.path.join(OUT, old))

        sections = [f"    {obj}(.text)\n" for obj in objects]
        # Without SUBALIGN the linker would move a piece that starts at an odd halfword.
        put(os.path.join(SATURN, p.name + ".ld"),
            'OUTPUT_FORMAT("elf32-sh")\n' + self.provided() +
            'SECTIONS\n{\n'
            f'  .text 0x{p.base:08X} : SUBALIGN(2)\n  {{\n' +
            "".join(sections) + '  }\n' +
            '  .rest : { *(.data) *(.bss) *(COMMON) }\n'
            '  ASSERT(SIZEOF(.rest) == 0, "a C file defines a variable")\n'
            '  /DISCARD/ : { *(*) }\n}\n')
        put(os.path.join(SATURN, p.name + ".mk"),
            f"{p.name}_OBJS := " + " ".join(objects) + "\n" + "\n".join(rules) + "\n")
        return len(self.files), len(units)

    def provided(self):
        """PROVIDE lines for all names that the C may use. They have no effect on names that a piece defines."""
        words = set()
        for folder in ("src", "include"):
            for root, _, files in os.walk(os.path.join(HERE, folder)):
                for file in files:
                    if file.endswith((".c", ".h")):
                        with open(os.path.join(root, file)) as f:
                            words |= set(ADDRESSED.findall(f.read()))
        lines = [f"PROVIDE(_{kind}_{address} = 0x{address});" for kind, address in sorted(words)]
        lines += [f"PROVIDE(_{name} = 0x{address:08X});" for name, address in programs.own_names(self.p.name).items()]
        return "\n".join(lines) + "\n" if lines else ""

    def define(self, address, out):
        if address in self.refs or address in self.p.funcs:
            label = self.label(address, address) or "_" + self.name(address)
            if not label.startswith(".L"):
                out.append(f"\t.global {label}")
            out.append(f"{label}:")

    def lines(self, start, end):
        p = self.p
        out = []
        at = start
        while at < end:
            chunk_end, kind = self.kind_at[at] if at in self.kind_at else (None, None)
            if kind is None:
                # This file starts in the middle of a chunk of data.
                chunk_end, kind = next((e, k) for s, e, k in self.chunks if s <= at < e)
            chunk_end = min(chunk_end, end)
            if kind == "code":
                self.define(at, out)
                insn = p.code[at]
                word = p.u16(at)
                if insn.target is None:
                    out.append(f"\t{insn.text}")
                else:
                    label = self.label(insn.target, at)
                    if label:
                        out.append(f"\t{sh2.text(insn, label)}")
                    else:
                        out.append(f"\t.2byte 0x{word:04X}  /* {sh2.text(insn)} */")
            elif kind == "literal":
                self.define(at, out)
                if chunk_end - at == 4:
                    value = p.u32(at)
                    label = self.label(value, at)
                    out.append(f"\t.4byte {label}" if label else f"\t.4byte 0x{value:08X}")
                else:
                    out.append(f"\t.2byte 0x{p.u16(at):04X}")
            elif kind == "table":
                self.define(at, out)
                base = self.label(at, at)
                for target in p.tables[at]:
                    out.append(f"\t.2byte {self.label(target, at)} - {base}")
            else:
                self.data(at, chunk_end, out)
            at = chunk_end
        return out

    def data(self, start, end, out):
        p = self.p
        at = start
        while at < end:
            self.define(at, out)
            stop = at + 1
            while stop < end and stop - at < 16 and stop not in self.refs:
                stop += 1
            row = p.data[at - p.base:stop - p.base]
            out.append("\t.byte " + ",".join(f"0x{b:02X}" for b in row))
            at = stop


def main():
    names = sys.argv[1:] or list(programs.programs())
    for name in names:
        split = Split(programs.Program(name))
        files, units = split.write()
        print(f"split: {files:,} files in build/asm/{name}, {units} C units")


if __name__ == "__main__":
    main()
