#ifndef _OSK_SYSCALL_H_
#define _OSK_SYSCALL_H_

#include "types.h"
#include "hal.h"

/* Linux asm-generic 系统调用号（RISC-V 64 与 LoongArch 64 均遵循 asm-generic/unistd.h） */
#define SYS_getcwd        17
#define SYS_dup           23
#define SYS_dup3          24
#define SYS_mkdirat       34
#define SYS_unlinkat      35
#define SYS_chdir         49
#define SYS_openat        56
#define SYS_close         57
#define SYS_pipe2         59
#define SYS_getdents64    61
#define SYS_lseek         62
#define SYS_read          63
#define SYS_write         64
#define SYS_fstat         80
#define SYS_exit          93
#define SYS_exit_group    94
#define SYS_set_tid_addr  96
#define SYS_nanosleep     101
#define SYS_clock_gettime 113
#define SYS_sched_yield   124
#define SYS_times         153
#define SYS_uname         160
#define SYS_gettimeofday  169
#define SYS_getpid        172
#define SYS_getppid       173
#define SYS_brk           214
#define SYS_munmap        215
#define SYS_clone         220
#define SYS_execve        221
#define SYS_mmap          222
#define SYS_wait4         260

int64_t syscall_dispatch(uint64_t num, uint64_t a0, uint64_t a1,
                         uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5);

#endif /* _OSK_SYSCALL_H_ */
