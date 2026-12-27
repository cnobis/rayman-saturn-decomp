/* Sends commands to the CD block. The drive status in each response is stored in cd_status_last, so that
   cd_status_get_last can return it without another command. */
#include "common.h"
#include "lib/sega_cd.h"

extern CdCommand cd_empty_command;
extern CdStatus cd_status_last;

INCLUDE_ASM(PROGRAM, cd_empty_command);

void cd_command_clear(CdCommand *command) {
    u32 *blank = cd_empty_command.l;

    command->l[0] = blank[0];
    command->l[1] = blank[1];
}

/* For commands with a response of their own. Only the status byte of it is stored. */
s32 cd_command_query(s32 mask, CdCommand *command, CdCommand *response) {
    return cd_command_send(mask, command, response, 0);
}

s32 cd_command_run(s32 mask, CdCommand *command) {
    CdCommand response;

    return cd_command_send(mask, command, &response, 1);
}

#ifdef PROGRAM_cpk
/* In the older library these two are assembly because they change the interrupt mask inline. It also unpacks the status
   by halfwords. */
INCLUDE_ASM(cpk, cd_command_send);
INCLUDE_ASM(cpk, cd_status_copy_last);

void cd_status_unpack(CdCommand *response, CdStatus *status) {
    status->status = response->h[0] >> 8;
    status->position.part.repeats = response->h[0];
    status->position.part.track_type = response->h[1] >> 8;
    status->position.part.track = response->h[1];
    status->position.part.index = response->h[2] >> 8;
    status->sector = response->l[1] & 0xFFFFFF;
}
#else
/* mask is a set of HIRQ flags, all of which must be set. With is_status the whole response is stored as the drive
   status, otherwise only its first byte. */
s32 cd_command_send(s32 mask, CdCommand *command, CdCommand *response, s32 is_status) {
    s32 result = cd_exchange_guarded(mask, command, response);
    s32 level;

    if (result != 0)
        return result;
    level = interrupt_mask_get();
    CALLED_AS(s32 (*)(s32), interrupt_mask_set)(15);
    if (is_status != 0)
        cd_status_unpack(response, &cd_status_last);
    else
        cd_status_last.status = response->b[0];
    CALLED_AS(s32 (*)(s32), interrupt_mask_set)(level);
    return result;
}

void cd_status_copy_last(CdStatus *to) {
    s32 level = interrupt_mask_get();

    interrupt_mask_set(15);
    *to = cd_status_last;
    interrupt_mask_set(level);
}

void cd_status_unpack(CdCommand *response, CdStatus *status) {
    status->status = response->b[0];
    status->position.part.repeats = response->b[1];
    status->position.part.track_type = response->b[2];
    status->position.part.track = response->b[3];
    status->position.part.index = response->b[4];
    status->sector = response->l[1] & 0xFFFFFF;
}
#endif
