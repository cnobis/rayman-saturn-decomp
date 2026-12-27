/* The Moskito that the player rides is in platforms.h. */
#ifndef MOSKITO_H
#define MOSKITO_H

#include "object.h"
#include "types.h"

/* bosses/moskito.c */
void moskito_set_arena(Object *o);
void moskito_update(Object *o);
void moskito_take_hit(Object *o);

#endif
