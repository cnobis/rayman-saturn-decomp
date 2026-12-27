/* CD block commands for files (0x70 to 0x75), sectors (0x60 to 0x67) and filters (0x40 to 0x48).

   The block parses the disc's directories itself and gives every file of the current one an id. Ids 0 and 1 are the
   directory itself and its parent. */
#include "common.h"
#include "lib/sega_cd.h"

/* The block reads the directory through the filter and the partition with the same number and links them itself. */
s32 cd_command_change_directory(s32 filter, s32 file_id) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x70;
    command.l[1] = file_id;
    command.b[4] = filter;
    return cd_command_run(CD_FLAG_FILE_DONE, &command);
}

/* Loads directory entries into the block from file_id on. It holds 254 besides those of files 0 and 1, which are always
   there. */
s32 cd_command_read_directory(s32 filter, s32 file_id) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x71;
    command.l[1] = file_id;
    command.b[4] = filter;
    return cd_command_run(CD_FLAG_FILE_DONE, &command);
}

/* Tells which entries the block holds. Files 0 and 1 don't count. *is_end is set if they include the last one. */
s32 cd_command_get_file_range(s32 *start, s32 *length, s32 *is_end) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x72;
    result = cd_command_query(0, &command, &response);
    *length = response.h[1];
    *is_end = response.b[4];
    *start = response.l[1] & 0xFFFFFF;
    return result;
}

/* Must stay an inline function, or cd_command_get_file_info compiles differently. */
static __inline__ void take_low_24_bits(u32 *to, u32 from) {
    *to = from & 0xFFFFFF;
}

/* to receives a DirectoryEntry. */
s32 cd_command_get_file_info(s32 file_id, u16 *to) {
    CdCommand command;
    CdCommand response;
    u32 halfwords;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x73;
    command.l[1] = file_id;
    command.b[4] = 0;
    result = cd_command_query(0, &command, &response);
    if (result == 0) {
        take_low_24_bits(&halfwords, response.l[0]);
        result = cd_read_halfwords(halfwords, to);
    }
    return result;
}

/* first_sector counts from the start of the file. Never called. */
s32 cd_command_read_file(s32 filter, s32 file_id, s32 first_sector) {
    CdCommand command;

    cd_command_clear(&command);
    command.l[0] = first_sector;
    command.b[0] = 0x74;
    command.l[1] = file_id;
    command.b[4] = filter;
    return cd_command_run(CD_FLAG_FILE_DONE, &command);
}

/* The command that is being aborted may not have set CD_FLAG_FILE_DONE yet, so the flag is forced in cd_flags_seen. */
s32 cd_command_abort_file(void) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x75;
    cd_flags_seen_set(CD_FLAG_FILE_DONE);
    return cd_command_run(CD_FLAG_FILE_DONE, &command);
}

/* 0 stands for the 2048 bytes of user data, 1 to 3 include more of the header and trailer, and 255 leaves the setting
   unchanged. */
s32 cd_command_set_sector_length(s32 get_length, s32 put_length) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x60;
    command.b[1] = get_length;
    command.b[2] = put_length;
    return cd_command_run(CD_FLAG_SELECTOR_DONE, &command);
}

/* The sectors stay in the partition. */
s32 cd_command_get_sector_data(s32 partition, s32 start, s32 count) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x61;
    command.h[1] = start;
    command.b[4] = partition;
    command.h[3] = count;
    return cd_command_run(CD_FLAG_TRANSFER_DONE, &command);
}

s32 cd_command_delete_sector_data(s32 partition, s32 start, s32 count) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x62;
    command.h[1] = start;
    command.b[4] = partition;
    command.h[3] = count;
    return cd_command_run(CD_FLAG_TRANSFER_DONE, &command);
}

/* Like cd_command_get_sector_data, but the block deletes the sectors once they are read. Never called. */
s32 cd_command_take_sector_data(s32 partition, s32 start, s32 count) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x63;
    command.h[1] = start;
    command.b[4] = partition;
    command.h[3] = count;
    return cd_command_run(CD_FLAG_TRANSFER_DONE, &command);
}

/* Never called. */
s32 cd_command_put_sector_data(s32 filter, s32 count) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x64;
    command.b[4] = filter;
    command.h[3] = count;
    return cd_command_run(CD_FLAG_TRANSFER_DONE, &command);
}

/* The copies go through a filter and end up wherever it sends them. Never called. */
s32 cd_command_copy_sector_data(s32 partition, s32 start, s32 count, s32 filter) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x65;
    command.b[1] = filter;
    command.h[1] = start;
    command.b[4] = partition;
    command.h[3] = count;
    return cd_command_run(CD_FLAG_SECTORS_COPIED, &command);
}

s32 cd_command_move_sector_data(s32 partition, s32 start, s32 count, s32 filter) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x66;
    command.b[1] = filter;
    command.h[1] = start;
    command.b[4] = partition;
    command.h[3] = count;
    return cd_command_run(CD_FLAG_SECTORS_COPIED, &command);
}

/* Never called. */
s32 cd_command_get_copy_error(s32 *error) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x67;
    result = cd_command_query(0, &command, &response);
    *error = response.b[1];
    return result;
}

/* start is a FAD. The range is only tested if the filter's mode says so. */
s32 cd_command_set_filter_range(s32 filter, s32 start, s32 length) {
    CdCommand command;

    cd_command_clear(&command);
    command.l[0] = start;
    command.b[0] = 0x40;
    command.l[1] = length;
    command.b[4] = filter;
    return cd_command_run(CD_FLAG_SELECTOR_DONE, &command);
}

/* Never called. */
s32 cd_command_get_filter_range(s32 filter, u32 *start, u32 *length) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x41;
    command.b[4] = filter;
    result = cd_command_query(0, &command, &response);
    *start = response.l[0] & 0xFFFFFF;
    *length = response.l[1] & 0xFFFFFF;
    return result;
}

s32 cd_command_set_filter_subheader(s32 filter, CdFilterCondition *condition) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x42;
    command.b[1] = condition->channel;
    command.b[2] = condition->submode_mask;
    command.b[3] = condition->coding_mask;
    command.b[4] = filter;
    command.b[5] = condition->file_number;
    command.b[6] = condition->submode;
    command.b[7] = condition->coding;
    return cd_command_run(CD_FLAG_SELECTOR_DONE, &command);
}

s32 cd_command_get_filter_subheader(s32 filter, CdFilterCondition *condition) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x43;
    command.b[4] = filter;
    result = cd_command_query(0, &command, &response);
    condition->channel = response.b[1];
    condition->submode_mask = response.b[2];
    condition->coding_mask = response.b[3];
    condition->file_number = response.b[5];
    condition->submode = response.b[6];
    condition->coding = response.b[7];
    return result;
}

/* mode is a combination of FILTER_ in sega_stream.h. */
s32 cd_command_set_filter_mode(s32 filter, s32 mode) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x44;
    command.b[1] = mode;
    command.b[4] = filter;
    return cd_command_run(CD_FLAG_SELECTOR_DONE, &command);
}

s32 cd_command_get_filter_mode(s32 filter, s32 *mode) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x45;
    command.b[4] = filter;
    result = cd_command_query(0, &command, &response);
    *mode = response.b[1];
    return result;
}

/* which: bit 0 sets the target for sectors that pass, a partition, and bit 1 the filter that gets the others. */
s32 cd_command_set_filter_links(s32 filter, s32 which, s32 true_target, s32 false_target) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x46;
    command.b[1] = which;
    command.b[2] = true_target;
    command.b[3] = false_target;
    command.b[4] = filter;
    return cd_command_run(CD_FLAG_SELECTOR_DONE, &command);
}

/* Never called. */
s32 cd_command_get_filter_links(s32 filter, s32 *true_target, s32 *false_target) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x47;
    command.b[4] = filter;
    result = cd_command_query(0, &command, &response);
    *true_target = response.b[2];
    *false_target = response.b[3];
    return result;
}

/* flags 0 empties the one partition. Any other value is a bitmask of things to reset for all partitions and filters. */
s32 cd_command_reset_selector(s32 flags, s32 partition) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x48;
    command.b[1] = flags;
    command.b[4] = partition;
    return cd_command_run(CD_FLAG_SELECTOR_DONE, &command);
}
