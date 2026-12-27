/* The movie player is a separate program, which the game loads into work RAM low. */
#ifndef MOVIE_H
#define MOVIE_H

#include "types.h"

/* movie/player.c */
void movie_player_run(const char *name, u8 can_skip, const char *directory);

#endif
