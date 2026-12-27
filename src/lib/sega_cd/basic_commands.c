/* CD block commands 0x00 to 0x06.

   All files of commands follow the same pattern. A command whose response has a format of its own goes through
   cd_command_query. One that is answered with the drive status goes through cd_command_run, which also stores that
   status. The mask passed to either names the HIRQ flags that have to be set first, usually the flag that ends the
   previous command of the same type. The result is 0 or a CD_COMMAND_ error. */
#include "common.h"
#include "lib/sega_cd.h"

/* Flags of cd_command_initialize */
enum {
    START_RESET = 0x01,
    START_KEEP_FLAGS = 0x80 /* ignores the other flags */
};

/* Response to command 1 */
typedef struct {
    u8 flags;
    u8 version;
    u8 mpeg_version;
    u8 drive_version;
    u8 drive_revision;
} CdHardware;

s32 cd_answer_read_stable(CdCommand *response);

s32 cd_command_get_status(CdStatus *status) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x00;
    result = cd_command_send(0, &command, &response, 1);
    cd_status_unpack(&response, status);
    return result;
}

/* Status of the last command. This does not send a new one. */
s32 cd_status_get_last(CdStatus *status) {
    cd_status_copy_last(status);
    return 0;
}

/* The block writes a status report into the response registers from time to time. If they still hold the response to a
   command, the result is CD_COMMAND_NO_REPORT. */
s32 cd_status_read_report(CdStatus *status) {
    CdCommand response;
    s32 result = cd_answer_read_stable(&response);

    if (result != 0)
        return result;
    cd_status_unpack(&response, status);
    if (status->status == CD_STATUS_REJECTED || !(status->status & CD_STATUS_IS_REPORT))
        result = CD_COMMAND_NO_REPORT;
    return result;
}

/* A new report can arrive between two register reads, so all four are read until they come out the same twice. */
#ifdef PROGRAM_cpk
/* Assembly in the movie player, where the interrupt mask is changed inline */
INCLUDE_ASM(cpk, cd_answer_read_stable);
#else
s32 cd_answer_read_stable(CdCommand *response) {
    s32 result = CD_COMMAND_NO_ANSWER;
    s32 i;
    s32 level;
    CdCommand again;

    for (i = 0; i < 100; i++) {
        level = interrupt_mask_get();
        interrupt_mask_set(15);
        cd_command_registers_read(response);
        cd_command_registers_read(&again);
        interrupt_mask_set(level);
        if (response->l[0] == again.l[0] && response->l[1] == again.l[1]) {
            result = 0;
            break;
        }
    }
    return result;
}
#endif

/* Never called. */
void cd_command_get_hardware_info(CdHardware *hardware) {
    CdCommand command;
    CdCommand response;

    cd_command_clear(&command);
    command.b[0] = 0x01;
    cd_command_query(0, &command, &response);
    hardware->flags = response.b[2];
    hardware->version = response.b[3];
    hardware->mpeg_version = response.b[5];
    hardware->drive_version = response.b[6];
    hardware->drive_revision = response.b[7];
}

/* Folded into its caller this compiles differently. */
static __inline__ void take_low_24_bits(u32 *to, u32 from) {
    *to = from & 0xFFFFFF;
}

/* One long for each of 99 tracks, then one each for the first track, the last track and the lead-out */
s32 cd_command_read_contents_table(u16 *to) {
    CdCommand command;
    CdCommand response;
    u32 halfwords;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x02;
    result = cd_command_query(0, &command, &response);
    if (result == 0) {
        take_low_24_bits(&halfwords, response.l[0]);
        result = cd_read_halfwords(halfwords, to);
    }
    return result;
}

/* *out gets the first track of the session in the high byte and its FAD in the rest. Session 0 gives the number of
   sessions and the end of the disc. */
void cd_command_get_session(s32 session, s32 *out) {
    CdCommand command;
    CdCommand response;

    cd_command_clear(&command);
    command.b[0] = 0x03;
    command.b[1] = session;
    cd_command_query(0, &command, &response);
    *out = response.l[1];
}

/* standby_time is in seconds, after which a paused drive stops, and 0 selects the block's default. correction and
   retries say how often a bad sector is corrected and read again.

   A reset waits for CD_FLAG_SELECTOR_DONE, which a block that is being reset may not have set, so the flag is forced in
   cd_flags_seen. cd_drive_init, the only caller, never resets. */
s32 cd_command_initialize(s32 flags, s32 standby_time, s32 correction, s32 retries) {
    CdCommand command;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x04;
    command.b[1] = flags;
    command.h[1] = standby_time;
    command.b[6] = correction;
    command.b[7] = retries;
    if ((flags & (START_KEEP_FLAGS | START_RESET)) == START_RESET) {
        volatile s32 count = 10500; /* delay loop */

        while (count > 0)
            count--;
        cd_flags_seen_set(CD_FLAG_SELECTOR_DONE | CD_FLAG_ANSWERED);
        result = cd_command_run(CD_FLAG_SELECTOR_DONE, &command);
        if (result == 0)
            cd_flags_reset();
    } else
        result = cd_command_run(0, &command);
    return result;
}

/* Never called. The Saturn has no tray. */
s32 cd_command_open_tray(void) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x05;
    return cd_command_run(0, &command);
}

/* Waits for DRDY. A transfer to the block can also end before it has started, which counts as an error. The transfer is
   closed after any error. */
s32 cd_transfer_wait_ready(s32 to_block) {
    u16 flags;
    u32 halfwords;
    u16 wanted = CD_FLAG_DATA_READY;
    s32 result;

    if (to_block == CD_TRANSFER_TO_BLOCK)
        wanted = CD_FLAG_TRANSFER_DONE | CD_FLAG_DATA_READY;
    result = cd_flags_wait(wanted, &flags);

    if (to_block == CD_TRANSFER_TO_BLOCK && result == 0 && (flags & CD_FLAG_TRANSFER_DONE))
        result = CD_COMMAND_PUT_ENDED;
    if (result != 0)
        cd_command_end_transfer(&halfwords);
    cd_flags_write(~CD_FLAG_DATA_READY);
    return result;
}

/* *halfwords gets the number transferred. */
s32 cd_command_end_transfer(u32 *halfwords) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x06;
    result = cd_command_query(0, &command, &response);
    *halfwords = response.l[0] & 0xFFFFFF;
    cd_flags_write(~CD_FLAG_DATA_READY);
    return result;
}
