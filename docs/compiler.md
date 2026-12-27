# The compiler

The disc has two programs. The file `0` is the game. It is loaded at 0x06010000 and is 754,528 bytes long. `CPK.BIN`
is the movie player. It is loaded at 0x0024B000 and is 120,208 bytes long. In this repository they are called `main` and
`cpk`. Both contain Sega's file, CD and VDP libraries, but not the same versions.

Both were compiled with GNU C 2.6.3 for the SH-2. The most specific clue is a conditional branch that can't reach its
target: it is followed by a `bra` with `or r0,r0` in the delay slot. GCC 2.6.3 writes that and 2.7.2 no longer does.

## The patch

The code shows five changes that GNU made to the SH port after 2.6.3. `docker/gcc-2.6.3-sh.patch` adds them:

- MACH and MACL are not accepted as operands of arithmetic.
- A multiply always costs three instructions.
- A struct is not padded to a multiple of four bytes.
- The result of a division is an ordinary operand, where 2.6.3 names r0 in the pattern and copies from it.
- An `and` costs one to three instructions, where 2.6.3 has two to five.

We don't know which package the developers had. The file and CD libraries in `main` were built without these changes,
so the patch also adds the option `-mearly`, which turns all five off.

## Options

`config/units.tsv` has the options of every file in its last column.

| Options | Files |
|---|---|
| none, for `-O2 -m2` | The game |
| `-O -m2` | Sega's libraries, `src/movie/player.c` |
| `-O -m2 -fcall-saved-mach -fcall-saved-macl -mearly` | `sega_file` and `sega_cd` in `main` |
| `-m2` | `src/movie/entry.c`, which was compiled without optimization |
| `-O2 -m1 -fno-omit-frame-pointer` | newlib and GCC's support functions, built for the SH-1 |

## Assembler differences

The original assembler filled alignment gaps with zeros and padded each object to a multiple of four bytes. Today's GNU
assembler fills gaps in code with `nop` and leaves the end alone. The Makefile corrects both.

Objects start at a multiple of four and functions at a multiple of two. A zero halfword between two functions that no
literal pool needs is therefore the end of an original source file. Where there is no such sign, the file borders in
`src` are our choice.

## What the machine code says about the source

GCC 2.6.3 calls a `void` function through r1 and one with a result through r0. An r0 call whose result is dropped
usually means that the caller had no declaration. Our headers declare the real type, and such a call is written as
`UNDECLARED(function)()` or `CALLED_AS(type, function)()`. `include/calls.h` defines both.

Register allocation follows from the source more directly than in a modern compiler:

- Between two values of equal priority, the one created first gets the first register. Swapped registers point to the
  order of statements or declarations.
- Values with many uses and a short life go first. Copying a parameter before a loop, or sharing one counter between
  two loops, changes the registers of the whole loop.
- Identical ends of two branches are merged. If the original has both, the statements were in a different order.
- `exts` and `extu` show whether a byte or halfword is signed. The load instruction alone does not.

This is why some statements look odd. Comments like "compiles differently" mark the ones that can't be cleaned up.

## What is not C

`grep -rn INCLUDE_ASM src` finds every piece that is taken from the disc. Most are strings and tables. The functions
among them are:

- Code that changes the interrupt mask in SR inline: most of `sega_sound`, some functions in `sega_cd`, `sega_dma`,
  `sega_film`, `sega_pad` and `sega_vdp`, and `movie_player_init_display`.
- Interrupt stubs and other code that needs particular registers or instructions: the stubs in `src/console/vblank.c`,
  `slave_run_jobs`, `stack_pointer_set`, `system_trap_one`, `system_extend_heap`.
- `save_menu_draw`, `level_scroll_set_up_layer` and `film_decode_up_to_entry`, for which nobody has found matching C.
- `func_06010210`. It only matches with a `volatile` that nothing else justifies.

Other functions were assembly in the original and are not in `src` at all: `machine_init`, the game's interface to the
sound driver, sine and fixed-point arithmetic, the video decoder's inner loops, small functions for the cache,
interrupt mask and DMA, and GCC's own divide, multiply and shift routines.
