#ifndef SAVES_H
#define SAVES_H

#include "types.h"

/* Status codes of the BIOS backup library */
enum {
    BACKUP_DONE = 0,
    BACKUP_NO_DEVICE = 1,
    BACKUP_NOT_FORMATTED = 2,
    BACKUP_NOT_FOUND = 5,
    BACKUP_FOUND = 6, /* the file exists already */
    BACKUP_BROKEN = 8
};

/* The game's own code in save_answers_by_slot: the slot is empty and the device too full for a save */
#define SAVE_HAS_NO_ROOM -1

/* Second index of save_slot_summaries */
enum {
    SUMMARY_LIVES,
    SUMMARY_TINGS,
    SUMMARY_CAGES,
    SUMMARY_CONTINUES
};

extern s16 save_device;             /* 0 is the internal memory, 1 the cartridge */
extern u8 usable_save_count;        /* slots that hold a save or have room for one */
extern s32 save_answers_by_slot[4]; /* BACKUP_ codes. Slots are counted from 1 */
extern u8 save_slot_summaries[3][4];
extern u8 save_names[12];           /* four bytes for each slot */
#define SAVE_NAME(slot) (save_names + (slot) * 4 - 4) /* slot counts from 1 */

extern u8 save_map_place_bytes[24]; /* SavedPlace in saves/file.c */

extern u16 save_unpacked_size;
extern u16 save_packed_size;
extern u16 save_pack_bytes_read;
extern s16 save_pack_bytes_written;

/* saves/pack.c */
void save_pack(u8 *in, u8 *out);
s16 save_unpack(u8 *in, u8 *out);

/* saves/device_checks.c */
void save_question_move_choice(void);
void save_check_all(void);
void save_check_after_failure(void);
void save_show_failed_message(void);
void save_ask_erase(void);
s32 save_ask_write(void);

/* saves/file.c */
s32 save_device_is_absent(void);
s32 save_device_is_unusable(void);
void save_device_format(void);
s32 save_write(u8 slot);
s32 save_read(u8 slot);
void save_delete(void);
void save_count_usable_slots(void);

#endif
