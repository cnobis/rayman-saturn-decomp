# Changing the code

A change is fine as long as `scripts/build.sh` still prints OK for both programs. If one differs, the build lists the
functions with the first differences. A function whose length changed shifts everything behind it, so start with the
first one.

## One function

```sh
python3 -I tools/try_func.py player_take_hit test.c
```

This compiles `test.c`, compares `player_take_hit` with the disc and prints either EXACT or both versions side by side.
The file can be a modified copy of the one in `src`. For the movie player, add `cpk` as a third argument. Compiler
options go behind `--` and replace those of the file.

After a build, `build/asm/main` and `build/asm/cpk` have one assembly file per function.

## Files

Each C file becomes one object at one address, so it stands for a contiguous range of the program. The functions in it
have to be in address order. `config/units.tsv` lists program, start, end, source and options. A range has to start at
a multiple of four. Library files that are in both programs have two rows. Where the versions differ, the code checks
for `PROGRAM_main` or `PROGRAM_cpk`.

GCC puts the strings and constant tables of a function into the code right before that function. They must not be
copied into the C. `INCLUDE_ASM(main, pause_text);` includes the piece with that name from `build/asm` instead, and
works the same way for a function that has no C. In a file for both programs, write `PROGRAM` for `main`.

Variables are only declared `extern`. Their contents are part of the disc's data, and the linker rejects a C file
that defines one.

## Names

`config/symbols.txt` and `config/symbols_cpk.txt` map names to addresses for the linker and the split. To rename
something, change it there and in `src` and `include`. An address without an entry can be used as `func_ADDRESS` or
`D_ADDRESS`.

## The split

`tools/split.py` separates code from data by following branches, calls and pointers from the entry point. Where that
goes wrong, a line in `config/split.txt` corrects it. The docstring of `tools/program.py` explains the lines. If a new
C file has to start or end inside a piece, add a `file` line for that address.

## Game data

Everything made from the disc is in `data/` and `build/`, which git ignores. To have each commit checked for assembly,
disc files and other files that don't belong here, enable the hook once:

```sh
git config core.hooksPath scripts/hooks
```
