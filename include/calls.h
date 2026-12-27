/* GCC 2.6.3 calls a void function through r1 and one with a result through r0, and it extends s16 and u8 arguments as
   the prototype asks. The original was built with missing and wrong declarations. Where that changed the code, the
   call spells out the type it was compiled with, as in CALLED_AS(s32 (*)(), fade_in_begin)(). The headers hold the
   correct types. */
#ifndef CALLS_H
#define CALLS_H

#define CALLED_AS(FORM, ROUTINE) ((FORM)ROUTINE)

/* With no declaration in scope C89 assumes int f(). */
#define UNDECLARED(ROUTINE) CALLED_AS(s32 (*)(), ROUTINE)

#endif
