#ifndef _OSK_PROC_H_
#define _OSK_PROC_H_

#include "types.h"

#define MAX_PROCS     32
#define MAX_OPEN_FDS  32
#define MAX_PATH_LEN  256

typedef enum proc_state {
    PROC_UNUSED = 0,
    PROC_RUNNABLE,
    PROC_RUNNING,
    PROC_ZOMBIE
} proc_state_t;

typedef struct fd_entry {
    bool     used;
    uint8_t  kind;   /* 0: stdin/stdout/stderr, 1: ext4 file */
    uint32_t ino;
    uint64_t offset;
    uint64_t size;
} fd_entry_t;

typedef struct proc {
    pid_t        pid;
    pid_t        ppid;
    proc_state_t state;
    int          exit_code;
    uintptr_t    brk_start;
    uintptr_t    brk_cur;
    char         cwd[MAX_PATH_LEN];
    fd_entry_t   fds[MAX_OPEN_FDS];
} proc_t;

void    proc_init(void);
proc_t *proc_current(void);
int     proc_chdir(const char *path);
int     proc_exec_sync(const char *path, int argc, char *const argv[]);
void    proc_exit_current(int code);

#endif /* _OSK_PROC_H_ */
