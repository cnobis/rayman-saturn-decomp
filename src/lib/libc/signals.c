/* There are no signal handlers. libc_raise ends in system_kill, which exits. */
#include "common.h"
#include "lib/libc.h"

int libc_raise_state(Reent *state, int sig);
int libc_kill_state(Reent *state, int pid, int sig);
int libc_getpid_state(Reent *state);

int libc_raise(int sig) {
    return libc_raise_state(libc_current_state, sig);
}

int libc_raise_state(Reent *state, int sig) {
    return libc_kill_state(state, libc_getpid_state(state), sig);
}

int libc_fstat_state(Reent *state, int fd, struct stat *st) {
    int ret;

    system_error_code = 0;
    ret = system_file_status(fd, st);
    if (system_error_code != 0)
        state->errno_ = system_error_code;
    return ret;
}

int libc_kill_state(Reent *state, int pid, int sig) {
    int ret;

    system_error_code = 0;
    ret = system_kill(pid, sig);
    if (system_error_code != 0)
        state->errno_ = system_error_code;
    return ret;
}

int libc_getpid_state(Reent *state) {
    return system_process_id();
}
