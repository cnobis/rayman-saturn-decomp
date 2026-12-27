/* Interface to Sega's sound driver for the 68000. This is the version in the movie player. The names follow Sega's
   manual of the driver (ST-166).

   The movie player only loads the driver and selects an area map. The other commands and all status functions are never
   called: film_sound.c has its own code to start and stop a sound. */
#include "common.h"
#include "lib/libc.h"
#include "lib/sega_dma.h"
#include "lib/sega_pad.h"
#include "lib/sega_sound.h"

#define DRIVER_AREA_BYTES 0xB000 /* cleared before the driver is loaded */

/* SCSP control register. The value selects 4 Mbit of sound memory. */
#define SCSP_CONTROL (*(volatile u16 *)0x25B00400)
#define SCSP_MEMORY_4_MEGABITS 0x200

/* SMPC commands SNDON and SNDOFF */
#define SMPC_SOUND_ON 6
#define SMPC_SOUND_OFF 7
#define WAIT_FOR_SMPC() do ; while (SMPC_BUSY & 1) /* this form affects code generation */

/* Offsets in sound memory (the driver's own image fills them in) */
#define DRIVER_SYSTEM_TABLE (*(volatile s32 *)0x25A00400)
#define DRIVER_HOST_WORK (*(volatile s32 *)0x25A00404)
#define DRIVER_AREA_MAP (*(volatile s32 *)0x25A00408)
#define DRIVER_WORK_HIGH (*(volatile s16 *)0x25A00412) /* not long aligned, so it is read in halves */
#define DRIVER_WORK_LOW (*(volatile u16 *)0x25A00414)

typedef struct {
    s32 unk_0[2];
    s32 area_map; /* where the driver expects the area maps */
} SoundSystemTable;

/* The driver sets number to 0 when it has taken the command. */
typedef struct {
    u8 number;
    u8 reserved;
    u8 arguments[14];
} SoundCommand;

typedef struct {
    u16 high_left;
    u16 high_right;
    u16 middle_left;
    u16 middle_right;
    u16 low_left;
    u16 low_right;
} BandVolumes;

/* Shared memory of the driver (commands in and status out) */
typedef struct {
    SoundCommand commands[8];
    u16 song_status[8];   /* mode in the high byte, status in the low byte */
    u16 total_volumes[2]; /* left, right */
    BandVolumes band_volumes;
    u16 slot_positions[8]; /* see movie_sound_get_slot_position */
    u16 song_positions[8];
} SoundHostWork;

typedef struct {
    u16 mode; /* in the high byte */
    u8 status;
} SongStatus;

/* Area map entry. An area holds a tone bank, a sequence or a DSP program. */
typedef struct {
    u32 place; /* AREA_MAP_ENDS, type, number and offset in sound memory */
    s32 size;  /* AREA_IS_LOADED and the size */
} SoundArea;

#define AREA_MAP_ENDS 0x80000000
#define AREA_TYPE(PLACE) (((PLACE) & 0x70000000) >> 28)
#define AREA_NUMBER(PLACE) (((PLACE) & 0xF000000) >> 24)
#define AREA_OFFSET(PLACE) ((PLACE) & 0xFFFFF)
#define AREA_IS_LOADED 0x80000000

extern SoundSystemTable *movie_sound_system_table;
extern SoundHostWork *movie_sound_host_work;
extern SoundArea *movie_sound_area_map;

/* Pointers into *movie_sound_host_work */
extern volatile u16 *movie_sound_song_status;
extern volatile u16 *movie_sound_total_volumes;
extern volatile BandVolumes *movie_sound_band_volumes;
extern volatile u16 *movie_sound_slot_positions;
extern volatile u16 *movie_sound_song_positions;

extern s32 movie_sound_interface_work; /* never read */
extern SoundCommand *movie_sound_next_command;

void movie_clear_memory(void *to, s32 bytes);
void movie_sound_find_area(void **address, s32 **size, u16 type, u16 number);
void movie_sound_copy_and_wait(void *to, void *from, s32 bytes);

/* The size of the area maps is rounded up to a multiple of 4. A size that already is one grows by 4. */
void movie_sound_driver_load(SoundSetup *setup) {
    SoundHostWork *work;

    memory_copy_init();
    WAIT_FOR_SMPC();
    SMPC_BUSY = 1;
    SMPC_COMMAND = SMPC_SOUND_OFF;
    WAIT_FOR_SMPC();
    SCSP_CONTROL = SCSP_MEMORY_4_MEGABITS;
    movie_clear_memory((void *)SOUND_MEMORY, DRIVER_AREA_BYTES);
    movie_sound_copy_and_wait((void *)SOUND_MEMORY, setup->program, setup->program_size);
    movie_sound_system_table = (SoundSystemTable *)(DRIVER_SYSTEM_TABLE + SOUND_MEMORY);
    movie_sound_host_work = work = (SoundHostWork *)(DRIVER_HOST_WORK + SOUND_MEMORY);
    movie_sound_interface_work = ((DRIVER_WORK_HIGH << 16) | DRIVER_WORK_LOW) + SOUND_MEMORY;
    movie_sound_next_command = work->commands;
    movie_sound_area_map = (SoundArea *)(DRIVER_AREA_MAP + SOUND_MEMORY);
    movie_sound_song_status = work->song_status;
    movie_sound_slot_positions = work->slot_positions;
    movie_sound_song_positions = work->song_positions;
    movie_sound_total_volumes = work->total_volumes;
    movie_sound_band_volumes = &work->band_volumes;
    movie_sound_copy_and_wait((void *)(movie_sound_system_table->area_map + SOUND_MEMORY), setup->area_map,
                              setup->area_map_words * 2 + (4 - (setup->area_map_words * 2) % 4));
    WAIT_FOR_SMPC();
    SMPC_BUSY = 1;
    SMPC_COMMAND = SMPC_SOUND_ON;
    WAIT_FOR_SMPC();
}

/* If the area map has no such area, the data goes to whatever address is in the uninitialized pointer. */
void movie_sound_load_bank(void *from, s32 bytes, u16 type, u16 number) {
    void *to;
    s32 *size;

    movie_sound_find_area(&to, &size, type, number);
    movie_sound_copy_and_wait(to, from, bytes);
    *size |= AREA_IS_LOADED;
}

/* Each of these fills a free command slot and returns 0, or 1 if there is none. They mask interrupts inline and are in
   assembly. The driver's command number is given behind each. */

/* Command 8 (sent twice). Both times the function waits until the driver has taken it. */
INCLUDE_ASM(cpk, movie_sound_change_map);

INCLUDE_ASM(cpk, movie_sound_set_total_volume);       /* 0x82 */
INCLUDE_ASM(cpk, movie_sound_change_effect);          /* 0x83 */
INCLUDE_ASM(cpk, movie_sound_change_mixer);           /* 0x87 */
INCLUDE_ASM(cpk, movie_sound_change_mixer_parameter); /* 0x88 */
INCLUDE_ASM(cpk, movie_sound_check_hardware);         /* 0x89, waits for the driver's response and returns it */
INCLUDE_ASM(cpk, movie_sound_stop_dsp);               /* 0x0C */
INCLUDE_ASM(cpk, movie_sound_all_off);                /* 0x0D */
INCLUDE_ASM(cpk, movie_sound_start_song);             /* 1 */
INCLUDE_ASM(cpk, movie_sound_stop_song);              /* 2 */
INCLUDE_ASM(cpk, movie_sound_pause_song);             /* 3 */
INCLUDE_ASM(cpk, movie_sound_continue_song);          /* 4 */
INCLUDE_ASM(cpk, movie_sound_set_song_volume);        /* 5 */
INCLUDE_ASM(cpk, movie_sound_set_song_tempo);         /* 7 */
INCLUDE_ASM(cpk, movie_sound_send_midi);              /* 9 */
INCLUDE_ASM(cpk, movie_sound_send_midi_short);        /* 9 (no data bytes) */
INCLUDE_ASM(cpk, movie_sound_start_pcm);              /* 0x85 */
INCLUDE_ASM(cpk, movie_sound_stop_pcm);               /* 0x86 */
INCLUDE_ASM(cpk, movie_sound_change_pcm);             /* 0x8A */
INCLUDE_ASM(cpk, movie_sound_start_volume_analysis);  /* 0x0A */
INCLUDE_ASM(cpk, movie_sound_stop_volume_analysis);   /* 0x0B */
INCLUDE_ASM(cpk, movie_sound_set_cd_volume);          /* 0x80 */
INCLUDE_ASM(cpk, movie_sound_set_cd_pan);             /* 0x81 */

void movie_sound_get_song_status(SongStatus *out, u8 song) {
    out->mode = movie_sound_song_status[song] & 0xFF00;
    out->status = movie_sound_song_status[song];
}

void movie_sound_get_song_position(u16 *position, u8 song) {
    *position = movie_sound_song_positions[song];
}

/* In blocks of 4096 samples. position[0] is the right channel, or the only one in mono, and position[1] the left. */
void movie_sound_get_slot_position(u8 *position, u8 slot) {
    position[0] = movie_sound_slot_positions[slot] >> 8;
    position[1] = movie_sound_slot_positions[slot];
}

/* From the last volume analysis */
void movie_sound_get_total_volumes(u16 *left, u16 *right) {
    *left = movie_sound_total_volumes[0];
    *right = movie_sound_total_volumes[1];
}

void movie_sound_get_band_volumes(BandVolumes *out) {
    volatile BandVolumes *from = movie_sound_band_volumes;

    out->high_left = from->high_left;
    out->high_right = from->high_right;
    out->middle_left = from->middle_left;
    out->middle_right = from->middle_right;
    out->low_left = from->low_left;
    out->low_right = from->low_right;
}

void movie_clear_memory(void *to, s32 bytes) {
    libc_memset(to, 0, bytes);
}

/* Both results stay unset if there is no such area. */
void movie_sound_find_area(void **address, s32 **size, u16 type, u16 number) {
    u32 place = movie_sound_area_map[0].place;
    s32 i;

    for (i = 1; !(place & AREA_MAP_ENDS); i++) {
        if (AREA_TYPE(place) == type && AREA_NUMBER(place) == number) {
            *address = (void *)(AREA_OFFSET(place) + SOUND_MEMORY);
            /* The address of the entry's size. It is written as a sum because the plain expression compiles
               differently. */
            *size = (s32 *)((s32)movie_sound_area_map + (i - 1) * sizeof(SoundArea) + 4);
            break;
        }
        place = *(volatile u32 *)&movie_sound_area_map[i].place;
    }
}

/* Converts -15..15 to the driver's sign and magnitude: 0 to 15 for one side, 17 to 31 for the other. */
u16 movie_sound_pack_pan(s8 pan) {
    return pan >= 0 ? pan : ~pan + 17;
}

void movie_sound_copy_and_wait(void *to, void *from, s32 bytes) {
    memory_copy_start(to, from, bytes);
    while (memory_copy_is_running())
        ;
}

/* While the last command is still pending, the search continues behind it, otherwise it starts at the first slot. The
   eighth slot is never used. */
s32 movie_sound_find_free_command(void) {
    if (movie_sound_next_command->number != 0) {
        if (movie_sound_next_command >= &movie_sound_host_work->commands[7])
            return 0;
        for (movie_sound_next_command++; movie_sound_next_command < &movie_sound_host_work->commands[7];
             movie_sound_next_command++) {
            if (movie_sound_next_command->number == 0)
                return 1;
        }
        return 0;
    }
    for (movie_sound_next_command = movie_sound_host_work->commands;
         movie_sound_next_command < &movie_sound_host_work->commands[7]; movie_sound_next_command++) {
        if (movie_sound_next_command->number == 0)
            return 1;
    }
    return 0;
}
