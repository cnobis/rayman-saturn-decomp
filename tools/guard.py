"""Keeps game data out of git: disc files, built programs and assembly from tools/split.py.

usage: python3 -I tools/guard.py             checks every tracked file
       python3 -I tools/guard.py --staged    checks the staged files, for scripts/hooks/pre-commit
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXTENSIONS = (".bin", ".iso", ".cue", ".cdi", ".elf", ".o", ".s", ".i", ".img", ".dta", ".cpk", ".bit", ".xmp",
              ".pal", ".plt", ".vig", ".wav", ".png", ".gz", ".zip", ".7z")
FOLDERS = ("data/", "build/")
LARGEST = 200_000  # config/symbols.txt is the largest file
# A label or an include as tools/split.py writes them
SPLIT = re.compile(rb"^(?:_?(?:func|D|L)_[0-9A-F]{8}:|\t\.include \"build/asm/)", re.M)


def files(staged):
    command = ["git", "diff", "--cached", "--name-only", "--diff-filter=ACMR"] if staged else ["git", "ls-files"]
    return subprocess.check_output(command, cwd=HERE, encoding="utf-8").splitlines()


def refusal(path):
    if path.startswith(FOLDERS):
        return "is in a directory for game data"
    if path.lower().endswith(EXTENSIONS):
        return "has an extension that is not allowed here"
    full = os.path.join(HERE, path)
    if not os.path.isfile(full):
        return None
    if os.path.getsize(full) > LARGEST:
        return f"is larger than {LARGEST:,} bytes"
    with open(full, "rb") as f:
        if SPLIT.search(f.read()):
            return "contains assembly from the split"
    return None


def main():
    failed = 0
    names = files("--staged" in sys.argv)
    for path in names:
        reason = refusal(path)
        if reason:
            failed += 1
            print(f"guard: {path} {reason}")
    if not failed:
        print(f"guard: {len(names)} files, no game data")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
