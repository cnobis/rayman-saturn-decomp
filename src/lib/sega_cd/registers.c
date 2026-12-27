/* Register access for the CD block.

   Clearing a HIRQ flag loses it for everyone else who waits for it. Before the library clears any, it adds the register
   to cd_flags_seen, and cd_exchange checks that copy. */
#include "common.h"
#include "lib/sega_cd.h"

/* HIRQ flags that were set and not yet consumed by a command */
extern u16 cd_flags_seen;

s32 cd_exchange(s32 mask, CdCommand *command, CdCommand *response);
void cd_command_registers_write(CdCommand *command);

/* CD_DATA at an address that can be read by longs (for DMA) */
s32 cd_data_address(void) {
    return 0x25818000;
}

u16 cd_flags_read(void) {
    return CD_HIRQ;
}

/* Clears the flags that are 0 in mask, except CMOK. Only cd_exchange clears that one. */
void cd_flags_clear(u16 mask) {
    cd_flags_seen |= CD_HIRQ;
    cd_flags_write(mask | CD_FLAG_ANSWERED);
}

void cd_flags_write(u16 mask) {
    CD_HIRQ = mask;
}

void cd_flags_reset(void) {
    cd_flags_write(CD_FLAG_ANSWERED | CD_FLAG_DISC_CHANGED | CD_FLAG_SELECTOR_DONE | CD_FLAG_TRANSFER_DONE
                   | CD_FLAG_SECTORS_COPIED | CD_FLAG_FILE_DONE | CD_FLAG_MPEG_DONE);
    cd_flags_seen = 0;
}

/* Makes the next command that needs these flags go through. */
void cd_flags_seen_set(u16 mask) {
    cd_flags_seen |= mask;
}

/* Never called. */
u16 cd_interrupt_mask_read(void) {
    return CD_HIRQ_MASK;
}

/* Never called. */
void cd_interrupt_mask_write(s32 mask) {
    CD_HIRQ_MASK = mask;
}

/* The data port of the MPEG card. Never called. */
s32 cd_mpeg_data_address(void) {
    return 0x25818028;
}

/* Reads a transfer with the CPU and closes it. */
s32 cd_read_halfwords(s32 count, u16 *to) {
    u32 halfwords;
    s32 result;
    s32 i;
    u16 *next;

    result = cd_transfer_wait_ready(CD_TRANSFER_FROM_BLOCK);
    if (result != 0)
        return result;
    next = to;
    for (i = 0; i < count; i++)
        *next++ = CD_DATA;
    result = cd_command_end_transfer(&halfwords);
    if (result != 0)
        return result;
    if (count != halfwords)
        return CD_COMMAND_WRONG_COUNT;
    return result;
}

#ifdef PROGRAM_cpk
/* Assembly in the movie player for the same reason as cd_answer_read_stable */
INCLUDE_ASM(cpk, cd_exchange_guarded);
#else
s32 cd_exchange_guarded(s32 mask, CdCommand *command, CdCommand *response) {
    s32 level = interrupt_mask_get();
    s32 result;

    interrupt_mask_set(15);
    result = cd_exchange(mask, command, response);
    interrupt_mask_set(level);
    return result;
}
#endif

/* Sends a command and waits for the response. The flags in mask, and CMOK from the previous command, must be set. mask
   is used up only if the block accepts the command. */
s32 cd_exchange(s32 mask, CdCommand *command, CdCommand *response) {
    /* Two separate variables compile differently. */
    struct {
        u16 flags;
        u8 status;
    } now;
    s32 result;

    cd_flags_seen |= CD_HIRQ;
    if ((cd_flags_seen & mask) != mask)
        return CD_COMMAND_BUSY;
    if (!(cd_flags_seen & CD_FLAG_ANSWERED))
        return CD_COMMAND_NOT_ANSWERED;
    cd_flags_write(~(mask | CD_FLAG_ANSWERED));
    cd_flags_seen &= ~CD_FLAG_ANSWERED;
    cd_command_registers_write(command);
    result = cd_flags_wait(CD_FLAG_ANSWERED, &now.flags);
    if (result != 0)
        return result;
    cd_command_registers_read(response);
    now.status = response->b[0];
    if (now.status == CD_STATUS_REJECTED)
        result = CD_COMMAND_REJECTED;
    else if (now.status & CD_STATUS_WAIT)
        result = CD_COMMAND_WAIT;
    if (result == 0)
        cd_flags_seen &= ~mask;
    return result;
}

s32 cd_flags_wait(u16 mask, u16 *flags_out) {
    s32 i;
    u16 flags;
    s32 result = CD_COMMAND_NO_ANSWER;

    for (i = 0; i < 0x240000; i++) {
        flags = CD_HIRQ;
        if (flags & mask) {
            result = 0;
            *flags_out = flags;
            break;
        }
    }
    return result;
}

#ifdef PROGRAM_cpk
void cd_command_registers_write(CdCommand *command) {
    CD_CR1 = command->h[0];
    CD_CR2 = command->h[1];
    CD_CR3 = command->h[2];
    CD_CR4 = command->h[3];
}
#else
void cd_command_registers_write(CdCommand *command) {
    u16 *halfwords = command->h;

    CD_CR1 = halfwords[0];
    CD_CR2 = halfwords[1];
    CD_CR3 = halfwords[2];
    CD_CR4 = halfwords[3];
}
#endif

void cd_command_registers_read(CdCommand *response) {
    response->h[0] = CD_CR1;
    response->h[1] = CD_CR2;
    response->h[2] = CD_CR3;
    response->h[3] = CD_CR4;
}
