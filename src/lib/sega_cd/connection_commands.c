/* CD block commands 0x30 to 0x32 for connecting the drive to a filter */
#include "common.h"
#include "lib/sega_cd.h"

/* CD_SELECTOR_NONE disconnects the drive. */
s32 cd_command_connect_drive(s32 filter) {
    CdCommand command;

    cd_command_clear(&command);
    command.b[0] = 0x30;
    command.b[4] = filter;
    return cd_command_run(CD_FLAG_SELECTOR_DONE, &command);
}

/* Never called. */
s32 cd_command_get_drive_connection(s32 *filter) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x31;
    result = cd_command_query(0, &command, &response);
    *filter = response.b[4];
    return result;
}

/* Gives the partition of the last sector that was stored. Never called. */
s32 cd_command_get_last_destination(s32 *partition) {
    CdCommand command;
    CdCommand response;
    s32 result;

    cd_command_clear(&command);
    command.b[0] = 0x32;
    result = cd_command_query(0, &command, &response);
    *partition = response.b[4];
    return result;
}
