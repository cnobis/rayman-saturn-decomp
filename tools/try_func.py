"""Compiles a C file and compares one of its functions with the disc.

usage: python3 -I tools/try_func.py FUNCTION FILE.c [PROGRAM] [-- FLAGS]
       prints EXACT, or both versions side by side with a ! at each line that differs

FUNCTION is a name or an address. PROGRAM is main or cpk, main if omitted. The compiler options are those of the file
that has the function in config/units.tsv, unless FLAGS are given. The build is not touched.
"""
import difflib
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program as programs  # noqa: E402
import sh2  # noqa: E402
import split as splits  # noqa: E402

HERE = programs.HERE
WORK = "build/try"
# As in the Makefile
ZERO_FILL = r"sed -E 's/^\t\.align[ \t]+([0-9]+)[ \t]*$/\t.p2align \1,0/'"
UNDEFINED = re.compile(r"^\s+U (_(?:func|D|L)_([0-9A-F]{8}))$", re.M)


class Function:
    def __init__(self, split, word):
        named = {split.name(address): address for address in split.p.funcs}
        self.address = named.get(word)
        if self.address is None and re.fullmatch(r"(func_|0x)?[0-9A-Fa-f]{8}", word):
            self.address = int(word[-8:], 16)
        if self.address not in split.p.funcs:
            raise SystemExit(f"try_func: {split.p.name} has no function {word}")
        self.name = split.name(self.address)
        ends = [end for start, end, _ in split.files if start <= self.address < end]
        self.end = min(ends + [address for address in split.p.funcs if address > self.address])


def shell(script):
    return subprocess.run([os.path.join(HERE, "scripts", "toolchain.sh"), "bash", "-c", script],
                          capture_output=True, text=True)


def build(source, f, flags, program):
    """Links the file so that the function is at its original address. Returns the image and the function's offset in
    it, or None and an error message."""
    os.makedirs(os.path.join(HERE, WORK), exist_ok=True)
    script = (
        f"W={WORK} && cpp -DPROGRAM={program} -DPROGRAM_{program} -undef -nostdinc -Iinclude {source} -o $W/t.i && "
        f"/opt/gcc-2.6.3/cc1 -quiet {flags} $W/t.i -o $W/cc1.s && "
        f"{ZERO_FILL} $W/cc1.s > $W/c.s && "
        # As END_ALIGN in the Makefile
        + ("printf '\\t.text\\n\\t.p2align 2,0\\n' >> $W/c.s && " if f.end % 4 == 0 else "") +
        "sh-elf-as -big --isa=sh2 -o $W/t0.o $W/c.s && "
        "sh-elf-nm -u $W/t0.o > $W/t.undef && sh-elf-nm $W/t0.o > $W/t.nm")
    done = shell(script)
    if done.returncode:
        return None, (done.stdout + done.stderr).strip()
    symbols = open(os.path.join(HERE, WORK, "t.nm")).read()
    found = re.search(rf"^([0-9a-f]+) T _{re.escape(f.name)}$", symbols, re.M)
    if not found:
        return None, f"{source} defines no function {f.name}"
    offset = int(found.group(1), 16)
    # The object itself has to start at a multiple of four.
    pad = (f.address - offset) & 2
    offset += pad
    undefined = open(os.path.join(HERE, WORK, "t.undef")).read()
    provide = [f"PROVIDE({symbol} = 0x{address});" for symbol, address in UNDEFINED.findall(undefined)]
    provide += [f"PROVIDE(_{name} = 0x{address:08X});" for name, address in programs.own_names(program).items()]
    with open(os.path.join(HERE, WORK, "t.ld"), "w") as out:
        out.write("\n".join(provide) + f"\nSECTIONS {{ .text 0x{f.address - offset:08X} : {{ *(.text) }} "
                  "/DISCARD/ : { *(*) } }\n")
    script = f"W={WORK} && "
    if pad:
        script += ("{ printf '\\t.text\\n\\t.short 0\\n'; cat $W/c.s; } > $W/p.s && "
                   "sh-elf-as -big --isa=sh2 -o $W/t2.o $W/p.s && ")
    script += (f"sh-elf-ld -EB -T $W/t.ld -o $W/t.elf $W/t{pad}.o && "
               "sh-elf-objcopy -O binary -j .text $W/t.elf $W/t.bin")
    done = shell(script)
    if done.returncode:
        return None, (done.stdout + done.stderr).strip()
    return open(os.path.join(HERE, WORK, "t.bin"), "rb").read(), offset


def lines(data, address):
    out = []
    for at in range(0, len(data) - 1, 2):
        word = int.from_bytes(data[at:at + 2], "big")
        insn = sh2.decode(word, address + at)
        out.append(sh2.text(insn) if insn else f".word 0x{word:04X}")
    return out


def compare(f, target, built):
    if built == target:
        return True, f"EXACT: {f.name}, {len(target)} bytes"
    ours, theirs = lines(built, f.address), lines(target, f.address)
    rows = [f"{f.name}: differs. {len(built)} bytes built, {len(target)} on the disc.",
            f"  {'the disc':<34}  built"]
    matcher = difflib.SequenceMatcher(None, theirs, ours, autojunk=False)
    for tag, a1, a2, b1, b2 in matcher.get_opcodes():
        if tag == "equal":
            for index in range(a1, a2):
                rows.append(f"  {theirs[index]:<34}  {ours[b1 + index - a1]}")
        else:
            for index in range(max(a2 - a1, b2 - b1)):
                left = theirs[a1 + index] if a1 + index < a2 else ""
                right = ours[b1 + index] if b1 + index < b2 else ""
                rows.append(f"! {left:<34}  {right}")
    return False, "\n".join(rows)


def attempt(name, source, program_name="main", flags=None):
    program = programs.Program(program_name)
    split = splits.Split(program)
    f = Function(split, name)
    if flags is None:
        flags = splits.flags_at(program_name, f.address)
    built, offset = build(source, f, flags, program_name)
    if built is None:
        return False, offset
    target = program.data[f.address - program.base:f.end - program.base]
    return compare(f, target, built[offset:offset + len(target)])


def main():
    args = sys.argv[1:]
    flags = None
    if "--" in args:
        flags = " ".join(args[args.index("--") + 1:])
        args = args[:args.index("--")]
    if len(args) < 2:
        raise SystemExit(__doc__)
    ok, text = attempt(args[0], args[1], args[2] if len(args) > 2 else "main", flags)
    print(text)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
