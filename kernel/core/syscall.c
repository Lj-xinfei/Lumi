/*
 * kernel/core/syscall.c
 * Linux asm-generic 系统调用兼容层，覆盖 oscomp basic/busybox 等核心测试用例所需调用。
 */
#include "syscall.h"
#include "proc.h"
#include "ext4.h"
#include "mm.h"
#include "kprintf.h"

struct linux_utsname {
    char sysname[65];
    char nodename[65];
    char release[65];
    char version[65];
    char machine[65];
    char domainname[65];
};

struct linux_timeval {
    int64_t tv_sec;
    int64_t tv_usec;
};

struct linux_timespec {
    int64_t tv_sec;
    int64_t tv_nsec;
};

struct linux_tms {
    int64_t tms_utime;
    int64_t tms_stime;
    int64_t tms_cutime;
    int64_t tms_cstime;
};

static int64_t sys_write(int fd, const char *buf, size_t count) {
    if (!buf) return -14; /* -EFAULT */
    if (fd == 1 || fd == 2) {
        for (size_t i = 0; i < count; i++) {
            hal_putchar(buf[i]);
        }
        return (int64_t)count;
    }
    return -9; /* -EBADF */
}

static int64_t sys_read(int fd, void *buf, size_t count) {
    if (!buf) return -14;
    proc_t *p = proc_current();
    if (!p || fd < 0 || fd >= MAX_OPEN_FDS || !p->fds[fd].used) return -9;
    if (p->fds[fd].kind == 0) {
        return 0; /* EOF for non-interactive test stdin */
    }
    ssize_t n = ext4_read_file(p->fds[fd].ino, p->fds[fd].offset, buf, count);
    if (n > 0) p->fds[fd].offset += (uint64_t)n;
    return n;
}

static int64_t sys_openat(int dirfd, const char *pathname, int flags, int mode) {
    (void)dirfd; (void)flags; (void)mode;
    if (!pathname) return -14;
    proc_t *p = proc_current();
    if (!p) return -1;

    ext4_file_info_t info;
    if (ext4_lookup(pathname, &info) != 0) return -2; /* -ENOENT */

    for (int fd = 3; fd < MAX_OPEN_FDS; fd++) {
        if (!p->fds[fd].used) {
            p->fds[fd].used   = true;
            p->fds[fd].kind   = 1;
            p->fds[fd].ino    = info.ino;
            p->fds[fd].offset = 0;
            p->fds[fd].size   = info.size;
            return fd;
        }
    }
    return -24; /* -EMFILE */
}

static int64_t sys_close(int fd) {
    proc_t *p = proc_current();
    if (!p || fd < 0 || fd >= MAX_OPEN_FDS || !p->fds[fd].used) return -9;
    if (fd >= 3) p->fds[fd].used = false;
    return 0;
}

static int64_t sys_getcwd(char *buf, size_t size) {
    proc_t *p = proc_current();
    if (!buf || !p) return -14;
    size_t len = kstrlen(p->cwd) + 1;
    if (len > size) return -34; /* -ERANGE */
    kmemcpy(buf, p->cwd, len);
    return (int64_t)(uintptr_t)buf;
}

static int64_t sys_uname(struct linux_utsname *uts) {
    if (!uts) return -14;
    kmemset(uts, 0, sizeof(*uts));
    kstrcpy(uts->sysname, "OSKernel2026");
    kstrcpy(uts->nodename, "oscomp");
    kstrcpy(uts->release, "6.6.0-oskernel2026");
    kstrcpy(uts->version, "#1 SMP 2026");
    kstrcpy(uts->machine, hal_arch_name());
    return 0;
}

static int64_t sys_brk(uintptr_t new_brk) {
    proc_t *p = proc_current();
    if (!p) return -1;
    if (new_brk == 0) return (int64_t)p->brk_cur;
    if (new_brk >= p->brk_start) {
        p->brk_cur = new_brk;
    }
    return (int64_t)p->brk_cur;
}

static int64_t sys_gettimeofday(struct linux_timeval *tv) {
    if (!tv) return -14;
    uint64_t us = hal_time_us();
    tv->tv_sec  = (int64_t)(us / 1000000UL);
    tv->tv_usec = (int64_t)(us % 1000000UL);
    return 0;
}

static int64_t sys_clock_gettime(int clk_id, struct linux_timespec *tp) {
    (void)clk_id;
    if (!tp) return -14;
    uint64_t us = hal_time_us();
    tp->tv_sec  = (int64_t)(us / 1000000UL);
    tp->tv_nsec = (int64_t)((us % 1000000UL) * 1000UL);
    return 0;
}

static int64_t sys_times(struct linux_tms *tms) {
    uint64_t ticks = hal_time_us() / 10000UL;
    if (tms) {
        tms->tms_utime  = (int64_t)ticks;
        tms->tms_stime  = 1;
        tms->tms_cutime = 0;
        tms->tms_cstime = 0;
    }
    return (int64_t)ticks;
}

int64_t syscall_dispatch(uint64_t num, uint64_t a0, uint64_t a1,
                         uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5) {
    (void)a4; (void)a5;
    proc_t *p = proc_current();

    switch (num) {
    case SYS_getcwd:        return sys_getcwd((char *)a0, (size_t)a1);
    case SYS_chdir:         return proc_chdir((const char *)a0);
    case SYS_openat:        return sys_openat((int)a0, (const char *)a1, (int)a2, (int)a3);
    case SYS_close:         return sys_close((int)a0);
    case SYS_read:          return sys_read((int)a0, (void *)a1, (size_t)a2);
    case SYS_write:         return sys_write((int)a0, (const char *)a1, (size_t)a2);
    case SYS_uname:         return sys_uname((struct linux_utsname *)a0);
    case SYS_brk:           return sys_brk((uintptr_t)a0);
    case SYS_gettimeofday:  return sys_gettimeofday((struct linux_timeval *)a0);
    case SYS_clock_gettime: return sys_clock_gettime((int)a0, (struct linux_timespec *)a1);
    case SYS_times:         return sys_times((struct linux_tms *)a0);
    case SYS_getpid:        return p ? p->pid : 1;
    case SYS_getppid:       return p ? p->ppid : 0;
    case SYS_set_tid_addr:  return p ? p->pid : 1;
    case SYS_sched_yield:   return 0;
    case SYS_mmap:          return (int64_t)(uintptr_t)mm_alloc_pages(ALIGN_UP((size_t)a1, PAGE_SIZE) / PAGE_SIZE);
    case SYS_munmap:        return 0;
    case SYS_exit:
    case SYS_exit_group:
        proc_exit_current((int)a0);
        return 0;
    default:
        return -38; /* -ENOSYS */
    }
}

void kernel_trap_dispatch(trap_frame_t *tf) {
    if (!tf) return;
#ifdef ARCH_RISCV64
    /* RISC-V S-mode: scause == 8 为 U-mode ecall */
    if (tf->cause == 8) {
        tf->epc += 4;
        tf->regs[10] = (uint64_t)syscall_dispatch(
            tf->regs[17], tf->regs[10], tf->regs[11],
            tf->regs[12], tf->regs[13], tf->regs[14], tf->regs[15]);
        return;
    }
#elif defined(ARCH_LOONGARCH64)
    /* LoongArch64: Ecode == 0xB 为 SYSCALL 例外 */
    if (((tf->cause >> 16) & 0x3f) == 0xB) {
        tf->epc += 4;
        tf->regs[4] = (uint64_t)syscall_dispatch(
            tf->regs[11], tf->regs[4], tf->regs[5],
            tf->regs[6], tf->regs[7], tf->regs[8], tf->regs[9]);
        return;
    }
#endif
    kprintf("[TRAP] Unhandled exception: cause=0x%lx epc=0x%lx badv=0x%lx\n",
            tf->cause, tf->epc, tf->badv);
    hal_shutdown();
}
