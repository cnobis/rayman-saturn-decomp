#include "common.h"
#include "lib/bios.h"

/* SMPC commands */
enum {
    SMPC_SSHON = 0x02,
    SMPC_SSHOFF = 0x03
};

/* BIOS vector of the function that the slave starts with */
#define VECTOR_SLAVE_CPU_ENTRY 0x94

extern volatile u8 *smpc_status_flag; /* bit 0 is set while a command runs */
extern volatile u8 *smpc_command_register;
extern s32 D_0608D7D8;                /* never read */

void slave_run_jobs();

static const u8 smpc_slave_commands[2] = { SMPC_SSHON, SMPC_SSHOFF };

void slave_start(void) {
    volatile u16 i;

    D_0608D7D8 = 0;
    while (*smpc_status_flag & 1) {
    }
    *smpc_status_flag = 1;
    *smpc_command_register = smpc_slave_commands[1];
    while (*smpc_status_flag & 1) {
    }
    for (i = 0; i < 1000; i++) {
    }
    SYS_SETSINT(VECTOR_SLAVE_CPU_ENTRY, slave_run_jobs);
    *smpc_status_flag = 1;
    *smpc_command_register = smpc_slave_commands[0];
    while (*smpc_status_flag & 1) {
    }
}

/* The main loop of the slave. It is in assembly because it sets the interrupt mask in SR. Its stack is at the top of
   work RAM low. It waits for SLAVE_WAKE, calls slave_job, clears it and starts over. */
INCLUDE_ASM(main, slave_run_jobs);
