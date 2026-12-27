"""Compares the built programs with the disc and names the functions that differ.

usage: python3 -I tools/match.py    exits 1 if a program differs

If a function has the wrong length, everything behind it differs too. Fix the first one listed first.
"""
import hashlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program as programs  # noqa: E402

SHOWN = 8


def compare(name, row):
    built = os.path.join(programs.HERE, "build", "saturn", name + ".bin")
    with open(os.path.join(programs.DISC, row["file"]), "rb") as f:
        theirs = f.read()
    if hashlib.sha1(theirs).hexdigest() != row["sha1"]:
        print(f"{name}: data/disc/{row['file']} is not the original program. Run tools/disc.py.")
        return False
    if not os.path.exists(built):
        print(f"{name}: not built")
        return False
    with open(built, "rb") as f:
        ours = f.read()
    if ours == theirs:
        print(f"{name}: OK, {len(ours):,} bytes, SHA-1 {row['sha1']}")
        return True
    differing = [i for i in range(min(len(ours), len(theirs))) if ours[i] != theirs[i]]
    print(f"{name}: differs in {len(differing):,} bytes, {len(ours):,} bytes built and {len(theirs):,} on the disc")
    program = programs.Program(name)
    counts = {}
    funcs = sorted(program.funcs)
    at = 0
    for index in differing:
        while at + 1 < len(funcs) and funcs[at + 1] <= program.base + index:
            at += 1
        counts.setdefault(funcs[at], [program.base + index, 0])[1] += 1
    for start, (first, count) in list(counts.items())[:SHOWN]:
        name_ = program.names.get(start, (f"func_{start:08X}",))[0]
        print(f"  {name_}: {count} bytes, the first at 0x{first:08X}")
    if len(counts) > SHOWN:
        print(f"  and {len(counts) - SHOWN} more functions")
    return False


def main():
    results = [compare(name, row) for name, row in programs.programs().items()]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
