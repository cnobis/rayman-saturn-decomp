# rayman-saturn-decomp

This is C source code for the Sega Saturn version of Rayman (1995). It was reconstructed from the machine code of the
USA release (T-17701G) and covers the game and its movie player, which is a separate program. Compiled with GCC 2.6.3,
both are identical to the originals.

## Build

You need Docker, Python 3.9 or later and a cue/bin image of your own disc.

```sh
python3 -I tools/disc.py "/path/to/Rayman (USA).cue"   # once, copies the two programs to data/disc
scripts/build.sh                                       # prints OK for each program that matches
```

The first build also makes a container image with the compiler, which takes a few minutes. The compiler is a 32-bit
x86 program, so Docker has to emulate it on ARM machines. Docker Desktop can.

The repository contains no game data. Texts, tables and the functions that are still assembly are cut from your copy
of the disc during the build, so you can't build without one.

## State

1,797 of the 1,880 functions in the game are C, and 654 of the 756 in the movie player. Most of the rest look like they
were written in assembly to begin with, or in C with inline assembly. [docs/compiler.md](docs/compiler.md) has the
details.

GCC and newlib keep their original names. All other names are ours. A name like `func_06010210` or `D_060AB638` is just
an address and means that we don't know yet what the function or variable is for.

## Where things are

`src/game/main_loop.c` runs the game and `src/game/level_loop.c` runs a level. [docs/game.md](docs/game.md) describes
a frame, the objects and the files on the disc. [docs/changing.md](docs/changing.md) is for changing the code.

| Directory | Contents |
|---|---|
| `src/game`, `src/level` | Main loops, demo, ending, checkpoints, timed levels |
| `src/objects`, `src/player` | The engine shared by all objects, and Rayman himself |
| `src/enemies`, `src/bosses`, `src/friends`, `src/platforms`, `src/effects` | Update functions of the object types |
| `src/world_map`, `src/menus`, `src/text` | Map, menus, fonts |
| `src/graphics`, `src/camera`, `src/transitions` | Drawing, scrolling, screen transitions |
| `src/console`, `src/loading`, `src/saves`, `src/sound` | Startup, pad, slave CPU, disc files, saved games, sound |
| `src/movie` | The movie player |
| `src/lib` | Sega's libraries, newlib and GCC's support functions |
| `include` | One header per subsystem |

## Rights

We claim no rights in any of this. Rayman belongs to Ubisoft and the Saturn libraries to Sega, and neither company has
anything to do with this project. The GCC files (`src/lib/gcc`, `include/lib/fp_bit.h`, `include/lib/libgcc.h`) stay
under the [GPL](src/lib/gcc/COPYING), and the newlib files (`src/lib/libc`) under
[their own licenses](src/lib/libc/COPYING).
