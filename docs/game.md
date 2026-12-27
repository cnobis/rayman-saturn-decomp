# How the game works

The game stays in work RAM high all the time. `main` in `src/console/entry.c` calls `game_run`, which never returns. Its
loops are nested by reset, title screen, game or demo, and visit to the world map. The innermost one shows the map and
then calls `world_run`, which loads a world and runs its levels until the player leaves for the map or the game is over.
The loops end through flags such as `level_change_requested`, `world_exit_requested`, `game_over` and `reset_requested`,
which any function can set.

## A frame

`level_frame` in `src/game/level_loop.c` runs 60 times a second, once per vblank.

1. It reads the pad and handles pause.
2. `slave_start_frame` starts the slave CPU on the scrolling.
3. `level_frame_begin` runs fades and the clock, then `objects_update` updates every active object.
4. `player_update` advances the animations, runs the player according to `player_mode`, moves all objects, moves the
   camera and rebuilds the list of objects in play (`active_ids`). The objects therefore react to the player's position
   from the frame before.
5. The VDP1 command list is written: background sprites, then the objects from layer 7 to layer 1 with the player
   between layers 3 and 2, then status display and text.
6. It waits for the slave and then in `frame_change_wait` for the next vblank, which swaps the frame buffers.

While `player_override` is set, for instance at the end of a level, `player_run_override` replaces steps 3 and 4. If a
frame takes longer than one vblank, the game slows down, but the background is scrolled twice to keep its speed.

## Objects

Everything that moves is an `Object` (`include/object.h`). The objects of a level come from its file as one array
(`level_objects.list`) and refer to each other by index. The player is not in that array but in the variable `player`.

`type` selects the behavior. `type_flags[type]` turns shared parts of `object_update` on and off, such as ground
detection, the script and contact with the player. `type_routines[type]` is the function for the type itself. Types
without one only follow their script. `include/object_types.h` lists the types.

`state` and `step` select an entry of `states[state][step]`. That `Step` holds the animation, the speed to either side,
a sound, flags such as "can be hit" and the gravity rule. When the animation ends, the object goes on to `next_state`
and `next_step`, so much of what looks like logic is in the tables of the level file. The player works the same way,
and `include/player_steps.h` has the names of his steps.

Only objects near the screen are active. One that goes out of range is reset to its start (`src/objects/in_play.c`),
unless its type says otherwise. Collected things and opened cages are remembered in `object_done_bits`, which are part
of a saved game.

The fields called `own_` mean something different for each type. The update function of the type says what.

## Scripts

A script is bytecode in the level file. `include/script.h` lists the opcodes. A script makes an object walk, wait, change
state, loop, call a label or test a condition. `script_update` runs commands until it gets to one that takes time, such
as walking for a number of frames. That one stays in `command`, where `object_follow_command` or the type's own function
carries it out. Events jump to a label: an enemy that sees the player or gets hit calls `script_go_to_label`.

## The two CPUs

The master runs the game. The slave scrolls the level and its background, plots particles into the frame buffer and
draws the drifting dots of a few levels. It sleeps in `slave_run_jobs` until the master sets `slave_job` and wakes it.

During a level that job is `slave_run_commands`. It reads a queue to which the master keeps appending until it writes
`JOB_END`. The slave leaves the new scroll position in the same memory. The two caches are not coherent, so shared
values are read through `CACHE_THROUGH`. See `src/console/slave_cpu_jobs.c`.

## Files on the disc

Each world has a directory. `level_load` builds the file names from letters for the world, the level number and
an extension. All numbers are big-endian.

| Extension | Contents | Goes to |
|---|---|---|
| `.DTA` | Objects with their animations, steps and scripts. A memory image with absolute pointers, so it only works at its original address | Work RAM low |
| `.IMG` | Sprites | VDP1 memory |
| `.XMP` | Map: width and height as halfwords, then a `MapCell` of four bytes per tile | Work RAM low |
| `.BIT` | Tiles and full-screen pictures | VDP2 memory |
| `.PAL`, `.PLT` | Palettes, and the palette number of each tile | Variables |
| `.VIG` | Pictures that are processed before they are shown, such as those of the loading screens | `work_buffer` |

`src/loading` reads them. Sprite palettes, text and tables such as `type_flags` are in the program itself.

There is one sound bank per world for the effects, which Sega's driver plays on the 68000. The music is CD audio.
The movies are Cinepak films. `src/game/play_movie.c` loads the player over work RAM low and calls its first address, so
the objects that were there have to be loaded again.
