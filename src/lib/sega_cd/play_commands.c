/* CD block commands 0x10 to 0x12. Positions are packed into three bytes by cd_position_pack. */
#include "common.h"
#include "lib/sega_cd.h"

void cd_position_pack(CdPosition *position, u8 *to);

s32 cd_command_play(CdPlay *play) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x10;
    cd_position_pack((CdPosition *)&play->start_mode, &command.b[1]);
    command.b[4] = play->repeat;
    cd_position_pack((CdPosition *)&play->end_mode, &command.b[5]);
    return cd_command_run(0, &command);
}

/* Packed forms of CD_POSITION_DEFAULT and CD_POSITION_UNCHANGED */
INCLUDE_ASM(PROGRAM, cd_position_default_bytes);

#ifdef PROGRAM_cpk
/* The movie player's compiler copied these as structs. */
typedef struct {
    u8 b[3];
} PackedPosition;

extern PackedPosition cd_position_default_bytes;
extern PackedPosition cd_position_unchanged_bytes;

#define COPY_PACKED(to, from) (*(PackedPosition *)(to) = (from))
#else
extern u8 cd_position_default_bytes[4];
extern u8 cd_position_unchanged_bytes[4];

#define COPY_PACKED(to, from) ((to)[0] = (from)[0], (to)[1] = (from)[1], (to)[2] = (from)[2])
#endif

/* A FAD with bit 23 set, or a zero followed by track and index */
void cd_position_pack(CdPosition *position, u8 *to) {
    u8 *bytes = (u8 *)position;

    switch (position->type) {
    case CD_POSITION_TRACK:
        to[0] = 0;
        to[1] = bytes[4];
        to[2] = bytes[5];
        break;
    case CD_POSITION_SECTOR:
        to[0] = bytes[5] | 0x80;
        to[1] = bytes[6];
        to[2] = bytes[7];
        break;
    case CD_POSITION_UNCHANGED:
        COPY_PACKED(to, cd_position_unchanged_bytes);
        break;
    case CD_POSITION_DEFAULT:
    default:
        COPY_PACKED(to, cd_position_default_bytes);
        break;
    }
}

/* Seeks and pauses there. CD_POSITION_DEFAULT stops the drive. */
s32 cd_command_seek(CdPosition *position) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x11;
    cd_position_pack(position, &command.b[1]);
    return cd_command_run(0, &command);
}

/* Fast forward for direction 0, rewind for 1. Never called. */
s32 cd_command_scan(u8 direction) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x12;
    command.b[1] = direction;
    return cd_command_run(0, &command);
}
