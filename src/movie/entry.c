/* Entry point of the movie player. The game calls the first address of the program with the arguments of
   movie_player_run: the name of a film, 1 if it can be skipped, and its directory. */
#include "common.h"
#include "lib/libgcc.h"
#include "movie.h"

/* Only name is declared. The other two arguments are still in their registers when movie_player_run is called. */
void movie_player_main(const char *name) {
    run_constructors_once();
    UNDECLARED(movie_player_run)(name);
}
