/* BIOS services under Sega's names. The BIOS keeps a pointer to each at a fixed address in work RAM high. They have no
   parameter lists because the game was compiled without prototypes for them. */
#ifndef LIB_BIOS_H
#define LIB_BIOS_H

#include "types.h"

#define SYS_EXECDMP (*(void (**)())0x0600026C)  /* exits to the console's CD player */
#define SYS_SETUINT (*(void (**)())0x06000300)  /* SCU interrupt handler: vector, function */
#define SYS_SETSINT (*(s32 (**)())0x06000310)   /* the same for an interrupt of this SH-2 */
#define SYS_CHGSYSCK (*(void (**)())0x06000320) /* system clock */
#define SYS_GETSYSCK (*(s32 *)0x06000324)       /* the current system clock */
#define SYS_CHGSCUIM (*(void (**)())0x06000344) /* SCU interrupt mask: AND value, OR value */

#endif
