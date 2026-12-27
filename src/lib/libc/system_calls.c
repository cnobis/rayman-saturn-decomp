/* System calls. system_trap loads the number and the arguments into registers and traps. The game itself never makes
   one.

   Bug: system_trap is meant to store the error in system_error_code, but the registers of the store are swapped. It
   writes to the address given by the error number, and system_error_code stays 0. */
#include "common.h"
#include "lib/libc.h"

enum {
    CALL_EXIT = 1,
    CALL_FORK = 2,
    CALL_READ = 3,
    CALL_WRITE = 4,
    CALL_OPEN = 5,
    CALL_CLOSE = 6,
    CALL_EXECV = 11,
    CALL_CHMOD = 15,
    CALL_CHOWN = 16,
    CALL_LSEEK = 19,
    CALL_STAT = 38,
    CALL_PIPE = 42,
    CALL_EXECVE = 59,
    CALL_UTIME = 201,
    CALL_WAIT = 202
};

/* Assembly with up to three arguments */
int system_trap();

int system_open(const char *path, int flags, int mode);
int system_read(int fd, char *buf, int len);
int system_seek(int fd, int pos, int whence);
int system_write(int fd, const char *buf, int len);
int system_close(int fd);

/* Never called. */
int libc_open_state(Reent *state, const char *path, int flags, int mode) {
    int ret;

    system_error_code = 0;
    ret = system_open(path, flags, mode);
    if (system_error_code != 0)
        state->errno_ = system_error_code;
    return ret;
}

int libc_close_state(Reent *state, int fd) {
    int ret;

    system_error_code = 0;
    ret = system_close(fd);
    if (system_error_code != 0)
        state->errno_ = system_error_code;
    return ret;
}

int libc_lseek_state(Reent *state, int fd, int pos, int whence) {
    int ret;

    system_error_code = 0;
    ret = system_seek(fd, pos, whence);
    if (system_error_code != 0)
        state->errno_ = system_error_code;
    return ret;
}

int libc_read_state(Reent *state, int fd, void *buf, int count) {
    int ret;

    system_error_code = 0;
    ret = system_read(fd, buf, count);
    if (system_error_code != 0)
        state->errno_ = system_error_code;
    return ret;
}

int libc_write_state(Reent *state, int fd, const void *buf, int count) {
    int ret;

    system_error_code = 0;
    ret = system_write(fd, buf, count);
    if (system_error_code != 0)
        state->errno_ = system_error_code;
    return ret;
}

int system_read(int fd, char *buf, int len) {
    return system_trap(CALL_READ, fd, buf, len);
}

int system_seek(int fd, int pos, int whence) {
    return system_trap(CALL_LSEEK, fd, pos, whence);
}

/* Trap 1 with one argument. What it is for is unknown. Never called. */
INCLUDE_ASM(main, system_trap_one);

int system_write(int fd, const char *buf, int len) {
    return system_trap(CALL_WRITE, fd, buf, len);
}

int system_close(int fd) {
    return system_trap(CALL_CLOSE, fd, 0, 0);
}

/* Returns the old end of the heap. If that is already above the stack, it prints a message and aborts. The new end is
   not checked. Assembly, because it reads the stack pointer. */
INCLUDE_ASM(main, system_extend_heap);

/* Every file is a terminal. */
int system_file_status(int fd, struct stat *st) {
    st->st_mode = S_IFCHR;
    return 0;
}

/* mode is dropped. */
int system_open(const char *path, int flags, int mode) {
    return system_trap(CALL_OPEN, path, flags, 0);
}

/* Never called. */
int system_always_fails() {
    return -1;
}

int system_is_terminal(int fd) {
    return 1;
}

int system_exit(int status) {
    return system_trap(CALL_EXIT, status, 0, 0);
}

/* Exits for any process and signal. */
int system_kill(int pid, int sig) {
    return system_trap(CALL_EXIT, 0xdead, 0, 0);
}

int system_process_id(void) {
    return 1;
}

/* None of the functions below are ever called. */
void system_do_nothing(void) {
}

int system_path_status(const char *path, struct stat *st) {
    return system_trap(CALL_STAT, path, st, 0);
}

int system_change_mode(const char *path, short mode) {
    return system_trap(CALL_CHMOD, path, mode);
}

int system_change_owner(const char *path, short owner, short group) {
    return system_trap(CALL_CHOWN, path, owner, group);
}

int system_set_file_times(const char *path, void *times) {
    return system_trap(CALL_UTIME, path, times);
}

int system_fork(void) {
    return system_trap(CALL_FORK);
}

int system_wait(void) {
    return system_trap(CALL_WAIT);
}

int system_execute(const char *path, char **argv, char **envp) {
    return system_trap(CALL_EXECVE, path, argv, envp);
}

int system_execute_without_environment(const char *path, char **argv) {
    return system_trap(CALL_EXECV, path, argv);
}

int system_pipe(int *fds) {
    return system_trap(CALL_PIPE, fds);
}
