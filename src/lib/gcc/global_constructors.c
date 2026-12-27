/* C++ startup from libgcc2.c of GCC 2.6.3, which GCC calls at the start of every main. The game is C and both lists are
   empty. */
#include "common.h"
#include "lib/libgcc.h"

/* libgcc2.c leaves the return type out. With void instead of int this compiles differently. */
typedef int (*GlobalRoutine)();

extern GlobalRoutine __ctors[];
extern GlobalRoutine __ctors_end[];
extern GlobalRoutine __dtors[];
extern GlobalRoutine __dtors_end[];
extern s32 constructors_were_run;

/* Never called. */
void run_destructors(void) {
    GlobalRoutine *routine;

    for (routine = __dtors; routine < __dtors_end; routine++)
        (*routine)();
}

void run_constructors(void) {
    GlobalRoutine *routine;

    for (routine = __ctors_end; routine > __ctors;)
        (*--routine)();
}

void run_constructors_once(void) {
    if (!constructors_were_run) {
        constructors_were_run = 1;
        run_constructors();
    }
}
