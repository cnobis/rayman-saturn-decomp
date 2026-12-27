/* Includes build/asm/PROGRAM/NAME.s, a piece that tools/split.py cuts from the disc: a function that is not
   decompiled, or the strings and tables in front of one. PROGRAM is main or cpk. */
#ifndef INCLUDE_ASM_H
#define INCLUDE_ASM_H

#define INCLUDE_ASM_TEXT(PROGRAM, NAME) asm(".text\n\t.include \"build/asm/" #PROGRAM "/" #NAME ".s\"")
#define INCLUDE_ASM(PROGRAM, NAME) INCLUDE_ASM_TEXT(PROGRAM, NAME)

#endif
