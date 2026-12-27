/* Save files in the internal memory or on a cartridge. Access goes through the backup library in the BIOS.

   Each of the three slots has its own file. A save is a sequence of variables that save_pack compresses. save_write,
   save_read and save_read_summary have to go through the variables in the same order.

   A reset during a write would leave a damaged file, so the reset button is disabled around the library calls. The
   library is unpacked into the memory that slave_cpu_jobs.c uses for its queue. This works because no level runs at
   that time. */
#include "common.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "lib/libc.h"
#include "lib/sega_pad.h"
#include "menus.h"
#include "object.h"
#include "pad.h"
#include "player.h"
#include "saves.h"
#include "text.h"
#include "world_map.h"

/* SMPC commands */
enum {
    SMPC_RESET_ON = 25,
    SMPC_RESET_OFF = 26
};

#define SMPC_SEND(command)  \
    while (SMPC_BUSY & 1)   \
        ;                   \
    SMPC_BUSY = 1;          \
    SMPC_COMMAND = command; \
    while (SMPC_BUSY & 1)   \
        ;

/* BIOS entry points. The address of the library's function table is at 0x06000354. */
#define BACKUP_START() \
    (*(void (**)())0x06000358)((u8 *)0x060D3000, backup_library_work, backup_library_config)
#define BACKUP_ROUTINE(n) (*(s32 (***)())0x06000354)[n]
#define BACKUP_FORMAT BACKUP_ROUTINE(2)
#define BACKUP_GET_STATUS BACKUP_ROUTINE(3)
#define BACKUP_WRITE BACKUP_ROUTINE(4)
#define BACKUP_READ BACKUP_ROUTINE(5)
#define BACKUP_DELETE BACKUP_ROUTINE(6)
#define BACKUP_LIST BACKUP_ROUTINE(7)
#define BACKUP_SPLIT_DATE (*(void (***)())0x06000354)[9]
#define BACKUP_JOIN_DATE BACKUP_ROUTINE(10)

/* language in BackupEntry */
enum {
    BACKUP_JAPANESE = 0,
    BACKUP_ENGLISH = 1,
    BACKUP_FRENCH = 2,
    BACKUP_GERMAN = 3
};

/* Directory entry of the backup library */
typedef struct {
    s8 name[12];
    s8 comment[11];
    u8 language;
    s32 date;
    s32 size;
    s32 blocks;
} BackupEntry;

typedef struct {
    s32 total_bytes;
    s32 total_blocks;
    s32 block_bytes;
    s32 free_bytes;
    s32 free_blocks;
    s32 files_that_fit; /* of the size passed to BACKUP_GET_STATUS */
} BackupStatus;

/* A save file has a fixed size. The number of bytes in use is in the last halfword. */
#define PACKED_BYTES 1188
#define SAVE_FILE_BYTES (PACKED_BYTES + 2)

/* space that a new file needs (includes the overhead of the library) */
#define ROOM_FOR_SAVE 1276

/* Both save_pack and save_unpack go from the first to the second. */
#define FIRST_BUFFER ((u8 *)0x060E3000)
#define SECOND_BUFFER ((u8 *)0x060E3B00)

#define BASE_YEAR 1980 /* of the library's dates */

/* What a save holds of a place on the map */
typedef struct {
    u8 open : 1;
    u8 opening : 1;    /* the path to it is still being drawn */
    u8 done_count : 3; /* open cages */
    u8 rest : 3;
} SavedPlace;

/* MapPlace with bit fields for the flags */
typedef struct {
    u8 before[8];
    u8 open : 1;
    u8 paths_drawn : 1;
    u8 opening : 1;
    u8 rest : 5;
    u8 done_count;
    u8 behind[10];
} PlaceBits;

extern u8 backup_library_work[8192];
extern u8 backup_library_config[12];
extern BackupStatus backup_device_status;
extern BackupEntry save_directory_entry;
extern u8 save_date_parts[8]; /* year, month, day, hour, minute */

/* Both are 11 characters long. As s32 arrays they are copied in longs like in the original. */
extern s32 save_name_prefix[3];
extern s32 save_comment_text[3];
extern char save_date_format[];

extern s8 save_date_texts[32];

void save_pack_map_places(void) {
    s16 i;

    for (i = 0; i < PLACE_COUNT; i++) {
        s32 k = i; /* plain i compiles differently */
        SavedPlace *saved = (SavedPlace *)save_map_place_bytes;
        PlaceBits *place = (PlaceBits *)&map_places[i];

        saved[k].open = place->open;
        saved[k].opening = place->opening;
        saved[k].done_count = place->done_count;
    }
}

/* map_places[i] compiles differently here. */
void save_unpack_map_places(void) {
    s16 i;

    for (i = 0; i < PLACE_COUNT; i++) {
        u8 *places = (u8 *)map_places;
        s16 size = sizeof(PlaceBits);

        ((PlaceBits *)(places + i * size))->open = ((SavedPlace *)&save_map_place_bytes[i])->open;
        ((PlaceBits *)(places + i * size))->opening = ((SavedPlace *)&save_map_place_bytes[i])->opening;
        ((PlaceBits *)(places + i * size))->done_count = ((SavedPlace *)&save_map_place_bytes[i])->done_count;
    }
}

void save_put_bytes(u8 **position, u8 *source, u16 count) {
    u8 *target = *position;

    memcpy(target, source, count);
    *position += count;
    save_unpacked_size += count;
}

void save_get_bytes(u8 **source, u8 *target, u16 count) {
    u8 *position = *source;

    memcpy(target, position, count);
    *source += count;
}

/* Both advance the local variable data. */
#define PUT(variable) save_put_bytes(&data, (u8 *)&(variable), sizeof(variable))
#define GET(variable) save_get_bytes(&data, (u8 *)&(variable), sizeof(variable))

/* PlayerCounters without the unused bytes at its end */
#define COUNTER_BYTES 10

/* Uses the locals name and length. */
#define MAKE_FILE_NAME(slot)            \
    memcpy(name, save_name_prefix, 11); \
    length = strlen(name);              \
    UNDECLARED(number_to_text)(slot, name + length, 10)

s32 save_device_is_absent(void) {
    s32 result = 0;

    if (reset_requested)
        return 0;
    SMPC_SEND(SMPC_RESET_OFF)
    BACKUP_START();
    if (BACKUP_GET_STATUS((u16)save_device, 10, &backup_device_status) == BACKUP_NO_DEVICE)
        result = 1;
    SMPC_SEND(SMPC_RESET_ON)
    return result;
}

s32 save_device_is_unusable(void) {
    s32 result = 0;
    s32 status;

    if (reset_requested)
        return 0;
    SMPC_SEND(SMPC_RESET_OFF)
    BACKUP_START();
    status = BACKUP_GET_STATUS((u16)save_device, 10, &backup_device_status);
    switch (status) {
    case BACKUP_NO_DEVICE:
    case BACKUP_NOT_FORMATTED:
        result = 1;
    }
    SMPC_SEND(SMPC_RESET_ON)
    return result;
}

void save_device_format(void) {
    if (!reset_requested) {
        SMPC_SEND(SMPC_RESET_OFF)
        BACKUP_START();
        BACKUP_FORMAT((u16)save_device);
        SMPC_SEND(SMPC_RESET_ON)
    }
}

INCLUDE_ASM(main, save_name_prefix);

/* Returns a BACKUP_ code. Bug: if the device has no free block, nothing is saved and the result is still 0.
   pad_request_type then stays at REQUEST_CLOCK, and the pad stops responding. */
s32 save_write(u8 slot) {
    u8 unused[2692]; /* part of the original's stack frame */
    s8 name[20];
    u8 *data;
    s32 flipped;
    s32 length;
    s32 status = BACKUP_DONE;
    u8 *clock;
    u8 *buffer;

    if (reset_requested)
        return 0;
    pad_request_type = REQUEST_CLOCK;
    current_level = 0;
    save_unpacked_size = save_pack_bytes_written = save_packed_size = save_pack_bytes_read = 0;
    MAKE_FILE_NAME(slot);
    SMPC_SEND(SMPC_RESET_OFF)
    BACKUP_START();
    BACKUP_GET_STATUS((u16)save_device, 10, &backup_device_status);
    SMPC_SEND(SMPC_RESET_ON)
    if (backup_device_status.free_blocks) {
        strcpy(save_directory_entry.name, name);
        memcpy(save_directory_entry.comment, save_comment_text, 11);
        switch ((s8)text_language) {
        case 5:
            save_directory_entry.language = BACKUP_JAPANESE;
            break;
        case 2:
            save_directory_entry.language = BACKUP_FRENCH;
            break;
        case 1:
            save_directory_entry.language = BACKUP_GERMAN;
            break;
        case 0:
            save_directory_entry.language = BACKUP_ENGLISH;
            break;
        }

        /* The clock delivers BCD. */
        clock = clock_answer_ready;
        save_date_parts[0] = (u16)(clock[-1] >> 4) * 1000 + (u16)(clock[-1] & 15) * 100 + (u16)(clock[-2] >> 4) * 10
                             + (clock[-2] & 15) - BASE_YEAR;
        save_date_parts[1] = clock[-3] & 15;
        save_date_parts[2] = (clock[-4] >> 4) * 10 + (clock[-4] & 15);
        save_date_parts[3] = (clock[-5] >> 4) * 10 + (clock[-5] & 15);
        save_date_parts[4] = (clock[-6] >> 4) * 10 + (clock[-6] & 15);
        save_directory_entry.date = BACKUP_JOIN_DATE(save_date_parts);

        data = FIRST_BUFFER;
        buffer = data;
        save_put_bytes(&data, SAVE_NAME(slot), 4);
        PUT(continues_left);
        UNDECLARED(save_pack_map_places)();
        PUT(save_map_place_bytes);
        PUT(player_abilities);
        PUT(player_fist);
        save_put_bytes(&data, (u8 *)&player_counters, COUNTER_BYTES);
        PUT(player.hit_points);
        PUT(object_done_bits);
        PUT(timed_level_won_bits);
        PUT(button_config.jump_choice);
        PUT(button_config.fist_choice);
        PUT(button_config.third_choice);
        PUT(button_config.action_choice);
        PUT(button_config.music_volume);
        PUT(button_config.effects_volume);
        PUT(button_config.stereo);
        PUT(button_config.jump_argument);
        PUT(button_config.fist_argument);
        PUT(button_config.third_argument);
        PUT(button_config.action_argument);
        /* The position on the world map, or the copy that was made when the map was left */
        if (on_map_screen) {
            PUT(map_place);
            PUT(camera_x);
            PUT(camera_y);
            /* Bug: this stores the most significant byte, which is always 0. */
            flipped = (player.flags >> 1) & 1;
            save_put_bytes(&data, (u8 *)&flipped, 1);
        } else {
            PUT(current_map_place);
            PUT(map_camera_x);
            PUT(map_camera_y);
            PUT(map_player_flip);
        }
        PUT(progress_flags);
        save_pack(buffer, SECOND_BUFFER);
        *(u16 *)(SECOND_BUFFER + PACKED_BYTES) = save_pack_bytes_written;
        save_directory_entry.size = SAVE_FILE_BYTES;
        SMPC_SEND(SMPC_RESET_OFF)
        status = BACKUP_WRITE((u16)save_device, &save_directory_entry, SECOND_BUFFER, 0);
        SMPC_SEND(SMPC_RESET_ON)
        pad_request_type = REQUEST_PAD;
    }
    if (status == BACKUP_FOUND)
        status = BACKUP_DONE;
    return status;
}

/* Returns 1 if the file cannot be read. As in save_write, pad_request_type is not reset in that case. */
s32 save_read(u8 slot) {
    u8 entry[48];
    s8 name[20];
    u8 *data;
    s32 length;
    s32 status;
    s32 packed_size; /* compiles differently without this */

    if (reset_requested)
        return 0;
    pad_request_type = REQUEST_CLOCK;
    save_unpacked_size = save_pack_bytes_written = save_packed_size = save_pack_bytes_read = 0;
    MAKE_FILE_NAME(slot);
    data = FIRST_BUFFER;
    SMPC_SEND(SMPC_RESET_OFF)
    BACKUP_START();
    status = BACKUP_READ((u16)save_device, name, data);
    BACKUP_LIST((u16)save_device, name, 1, entry);
    SMPC_SEND(SMPC_RESET_ON)
    if (status)
        return 1;
    packed_size = *(u16 *)(FIRST_BUFFER + PACKED_BYTES);
    save_packed_size = packed_size;
    CALLED_AS(void (*)(), save_unpack)(data, SECOND_BUFFER);
    data = SECOND_BUFFER;
    save_get_bytes(&data, SAVE_NAME(slot), 4);
    GET(continues_left);
    GET(save_map_place_bytes);
    GET(player_abilities);
    GET(player_fist);
    save_get_bytes(&data, (u8 *)&player_counters, COUNTER_BYTES);
    GET(player.hit_points);
    GET(object_done_bits);
    GET(timed_level_won_bits);
    GET(button_config.jump_choice);
    GET(button_config.fist_choice);
    GET(button_config.third_choice);
    GET(button_config.action_choice);
    GET(button_config.music_volume);
    GET(button_config.effects_volume);
    GET(button_config.stereo);
    GET(button_config.jump_argument);
    GET(button_config.fist_argument);
    GET(button_config.third_argument);
    GET(button_config.action_argument);
    GET(current_map_place);
    GET(map_camera_x);
    GET(map_camera_y);
    GET(map_player_flip);
    map_place = current_map_place;
    camera_x = map_camera_x;
    camera_y = map_camera_y;
    ((ObjectFlags *)&player.flags_base)->flip = map_player_flip;
    GET(progress_flags);
    UNDECLARED(save_unpack_map_places)();
    buttons_bind();
    pad_request_type = REQUEST_PAD;
    return 0;
}

/* Reads what the save menu shows of a slot. The variables of the running game are overwritten, but the menu is only
   open outside a game.

   A damaged file returns 0 like a good one. The menu has to look at save_answers_by_slot to tell them apart. */
s32 save_read_summary(u8 slot) {
    u8 entry[48];
    s8 name[20];
    u8 *data;
    s32 length;
    s32 status;
    s32 i;
    s32 packed_size; /* as in save_read */

    if (reset_requested)
        return 0;
    save_unpacked_size = save_pack_bytes_written = save_packed_size = save_pack_bytes_read = 0;
    MAKE_FILE_NAME(slot);
    data = FIRST_BUFFER;
    SMPC_SEND(SMPC_RESET_OFF)
    BACKUP_START();
    status = BACKUP_READ((u16)save_device, name, data);
    BACKUP_LIST((u16)save_device, name, 1, entry);
    SMPC_SEND(SMPC_RESET_ON)
    save_answers_by_slot[slot] = status;
    if (status == BACKUP_BROKEN)
        return 0;
    if (status)
        return 1;
    packed_size = *(u16 *)(FIRST_BUFFER + PACKED_BYTES);
    save_packed_size = packed_size;
    CALLED_AS(void (*)(), save_unpack)(data, SECOND_BUFFER);
    data = SECOND_BUFFER;
    save_get_bytes(&data, SAVE_NAME(slot), 4);
    GET(continues_left);
    GET(save_map_place_bytes);
    GET(player_abilities);
    GET(player_fist);
    save_get_bytes(&data, (u8 *)&player_counters, COUNTER_BYTES);
    save_slot_summaries[slot - 1][SUMMARY_CONTINUES] = continues_left;
    save_slot_summaries[slot - 1][SUMMARY_CAGES] = 0;
    for (i = 0; i < PLACE_COUNT; i++)
        save_slot_summaries[slot - 1][SUMMARY_CAGES] += (save_map_place_bytes[i] >> 3) & 7;
    save_slot_summaries[slot - 1][SUMMARY_LIVES] = player_counters.lives;
    save_slot_summaries[slot - 1][SUMMARY_TINGS] = player_counters.ting_count;
    return 0;
}

void save_delete(void) {
    u8 unused[48]; /* part of the original's stack frame */
    s8 name[20];
    s32 length;

    if (!reset_requested) {
        MAKE_FILE_NAME(current_save_slot);
        SMPC_SEND(SMPC_RESET_OFF)
        BACKUP_START();
        BACKUP_DELETE((u16)save_device, name);
        SMPC_SEND(SMPC_RESET_ON)
    }
}

/* An empty slot is usable as long as the device has room for one more file. */
void save_count_usable_slots(void) {
    u8 unused[48]; /* part of the original's stack frame */
    u8 i;
    s32 left;
    s32 *answer;

    SMPC_SEND(SMPC_RESET_OFF)
    BACKUP_START();
    BACKUP_GET_STATUS((u16)save_device, 20, &backup_device_status);
    SMPC_SEND(SMPC_RESET_ON)
    usable_save_count = 0;
    left = backup_device_status.free_bytes;
    for (i = 0; i < 3; i++) {
        if (!save_read_summary(i + 1)) {
            usable_save_count++;
        } else {
            answer = &save_answers_by_slot[i + 1];
            if (*answer == BACKUP_NOT_FOUND) {
                if (left - ROOM_FOR_SAVE > 0) {
                    left -= ROOM_FOR_SAVE;
                    usable_save_count++;
                } else {
                    *answer = SAVE_HAS_NO_ROOM;
                }
            }
        }
    }
}

INCLUDE_ASM(main, save_date_format);

/* Never called. Bug: the texts of the three slots start one byte apart and overwrite each other. */
void save_date_print(u8 slot) {
    BackupEntry entry;
    u8 date[8];
    s8 name[20];
    s32 length;

    if (reset_requested)
        return;
    MAKE_FILE_NAME(slot);
    SMPC_SEND(SMPC_RESET_OFF)
    BACKUP_START();
    BACKUP_LIST((u16)save_device, name, 1, &entry);
    SMPC_SEND(SMPC_RESET_ON)
    BACKUP_SPLIT_DATE(entry.date, date);
    libc_sprintf(&save_date_texts[slot - 1], save_date_format, date[0] + BASE_YEAR, date[1], date[2], date[3], date[4]);
}

/* Never called. Bug: a character of the text is passed as the address of the text. */
s32 save_date_differs(u8 slot) {
    BackupEntry entry;
    u8 date[8];
    s8 name[20];
    s8 now[32];
    s32 length;

    if (reset_requested)
        return;
    MAKE_FILE_NAME(slot);
    SMPC_SEND(SMPC_RESET_OFF)
    BACKUP_START();
    BACKUP_LIST((u16)save_device, name, 1, &entry);
    SMPC_SEND(SMPC_RESET_ON)
    BACKUP_SPLIT_DATE(entry.date, date);
    libc_sprintf(now, save_date_format, date[0] + BASE_YEAR, date[1], date[2], date[3], date[4]);
    if (libc_strcmp(now, (s8 *)(s32)save_date_texts[slot - 1]) != 0)
        return 1;
    return 0;
}
