/* Execution starts at the first byte of the program, so main has to be the first function of the first file. */
#include "common.h"
#include "console.h"
#include "game.h"
#include "lib/libgcc.h"

/* GCC puts the call of run_constructors_once at the start of every main. game_run never returns. */
int main(void) {
    run_constructors_once();
    stack_pointer_set((void *)0x060FFC00);
    CALLED_AS(int (*)(), game_run)();
}
