/* CD block commands 0x50 to 0x56. Measuring and searching take two commands each: one starts the operation, the other
   fetches the result after CD_FLAG_SELECTOR_DONE is set. */
#include "common.h"
#include "lib/sega_cd.h"

s32 cd_command_get_buffer_size(s32 *sectors, s32 *partitions, s32 *free_sectors) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x50;
    result = cd_command_query(0, &command, &response);
    *free_sectors = response.h[1];
    *partitions = response.b[4];
    *sectors = response.h[3];
    return result;
}

s32 cd_command_get_sector_count(s32 partition, s32 *count) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x51;
    command.b[4] = partition;
    result = cd_command_query(0, &command, &response);
    *count = response.h[3];
    return result;
}

s32 cd_command_measure_data(s32 partition, s32 start, s32 count) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x52;
    command.h[1] = start;
    command.b[4] = partition;
    command.h[3] = count;
    return cd_command_run(CD_FLAG_SELECTOR_DONE, &command);
}

s32 cd_command_get_measured_data(u32 *halfwords) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x53;
    result = cd_command_query_when_ready(&command, &response);
    *halfwords = response.l[0] & 0xFFFFFF;
    return result;
}

/* Leaves CD_FLAG_SELECTOR_DONE set. */
s32 cd_command_query_when_ready(CdCommand *command, CdCommand *response) {
    if (!(cd_flags_read() & CD_FLAG_SELECTOR_DONE))
        return CD_COMMAND_BUSY;
    return cd_command_query(0, command, response);
}

s32 cd_command_get_sector_info(s32 partition, s32 position, CdSectorInfo *info) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x54;
    command.h[1] = position;
    command.b[4] = partition;
    result = cd_command_query(0, &command, &response);
    info->sector = response.l[0] & 0xFFFFFF;
    info->file_number = response.b[4];
    info->channel = response.b[5];
    info->submode = response.b[6];
    info->coding = response.b[7];
    return result;
}

/* Searches a partition from start on for a FAD, or for the nearest one below it. Never called. */
s32 cd_command_search_sector(s32 partition, s32 start, s32 sector) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x55;
    command.h[1] = start;
    command.l[1] = sector;
    command.b[4] = partition;
    return cd_command_run(CD_FLAG_SELECTOR_DONE, &command);
}

/* Never called. */
s32 cd_command_get_search_result(s32 *partition, s32 *position, u32 *sector) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x56;
    result = cd_command_query_when_ready(&command, &response);
    *position = response.h[1];
    *partition = response.b[4];
    *sector = response.l[1] & 0xFFFFFF;
    return result;
}
