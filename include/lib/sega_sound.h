/* Interface to Sega's sound driver, which runs on the 68000 */
#ifndef LIB_SEGA_SOUND_H
#define LIB_SEGA_SOUND_H

#include "types.h"

#define SOUND_MEMORY 0x25A00000

typedef struct {
    void *program;
    u16 program_size; /* in bytes */
    void *area_map;
    u16 area_map_words;
} SoundSetup;

/* lib/sega_sound/sound_driver.c */
void movie_sound_driver_load(SoundSetup *setup);
s32 movie_sound_change_map(s32 map);

#endif
