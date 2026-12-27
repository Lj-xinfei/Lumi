/*
 * kernel/core/proc.c
 * 进程控制块管理、Linux 兼容用户栈构造 (argc / argv / envp / auxv) 与同步执行控制。
 */
#include "proc.h"
#include "elf.h"
#include "ext4.h"
#include "hal.h"
#include "mm.h"
#include "kprintf.h"

#define USER_STACK_PAGES 16  /* 64KB 用户态初始栈 */

static proc_t g_procs[MAX_PROCS];
static proc_t *g_current = NULL;
static pid_t g_next_pid = 1;

static void init_stdio(proc_t *p) {
    kmemset(p->fds, 0, sizeof(p->fds));
    for (int i = 0; i < 3; i++) {
        p->fds[i].used = true;
        p->fds[i].kind = 0;
    }
}

void proc_init(void) {
    kmemset(g_procs, 0, sizeof(g_procs));
    g_procs[0].pid   = g_next_pid++;
    g_procs[0].ppid  = 0;
    g_procs[0].state = PROC_RUNNING;
    kstrcpy(g_procs[0].cwd, "/");
    init_stdio(&g_procs[0]);
    g_current = &g_procs[0];
}

proc_t *proc_current(void) {
    return g_current;
}

int proc_chdir(const char *path) {
    if (!path || !g_current) return -1;
    char target[MAX_PATH_LEN];

    if (path[0] == '/') {
        kstrncpy(target, path, sizeof(target) - 1);
        target[sizeof(target) - 1] = '\0';
    } else {
        kstrncpy(target, g_current->cwd, sizeof(target) - 1);
        target[sizeof(target) - 1] = '\0';
        size_t len = kstrlen(target);
        if (len > 1 && target[len - 1] != '/') {
            target[len++] = '/';
            target[len] = '\0';
        }
        kstrncpy(target + len, path, sizeof(target) - 1 - len);
        target[sizeof(target) - 1] = '\0';
    }

    ext4_file_info_t info;
    if (ext4_lookup(target, &info) != 0 || info.file_type != EXT4_FT_DIR) {
        return -1;
    }
    kstrncpy(g_current->cwd, target, sizeof(g_current->cwd) - 1);
    g_current->cwd[sizeof(g_current->cwd) - 1] = '\0';
    return 0;
}

/* 按照 System V ABI 规范在用户栈顶压入字符串、auxv、envp、argv 和 argc */
static uintptr_t build_user_stack(uintptr_t stack_top, int argc, char *const argv[],
                                  const elf_load_result_t *elf) {
    uintptr_t sp = stack_top;
    uintptr_t argv_ptrs[32];
    int n = MIN(argc, 31);

    for (int i = n - 1; i >= 0; i--) {
        size_t len = kstrlen(argv[i]) + 1;
        sp -= len;
        kmemcpy((void *)sp, argv[i], len);
        argv_ptrs[i] = sp;
    }

    /* 16 字节栈对齐 */
    sp = ALIGN_DOWN(sp, 16);

    /* Auxiliary Vector (AT_NULL, AT_PAGESZ, AT_PHDR, AT_PHENT, AT_PHNUM, AT_ENTRY) */
    uint64_t auxv[] = {
        3, elf->phdr_vaddr, /* AT_PHDR */
        4, elf->phent,      /* AT_PHENT */
        5, elf->phnum,      /* AT_PHNUM */
        6, PAGE_SIZE,       /* AT_PAGESZ */
        9, elf->entry,      /* AT_ENTRY */
        0, 0                /* AT_NULL */
    };
    sp -= sizeof(auxv);
    kmemcpy((void *)sp, auxv, sizeof(auxv));

    /* envp 结尾 NULL */
    sp -= sizeof(uint64_t);
    *(uint64_t *)sp = 0;

    /* argv 指针数组 + 结尾 NULL */
    sp -= sizeof(uint64_t);
    *(uint64_t *)sp = 0;
    for (int i = n - 1; i >= 0; i--) {
        sp -= sizeof(uint64_t);
        *(uint64_t *)sp = argv_ptrs[i];
    }

    /* argc */
    sp -= sizeof(uint64_t);
    *(uint64_t *)sp = (uint64_t)n;

    return sp;
}

int proc_exec_sync(const char *path, int argc, char *const argv[]) {
    elf_load_result_t elf;
    if (elf_load_from_ext4(path, &elf) != 0) {
        return -1;
    }

    void *ustack = mm_alloc_pages(USER_STACK_PAGES);
    if (!ustack) return -1;

    uintptr_t stack_top = (uintptr_t)ustack + USER_STACK_PAGES * PAGE_SIZE;
    uintptr_t sp = build_user_stack(stack_top, argc, argv, &elf);

    proc_t *cur = proc_current();
    cur->brk_start = ALIGN_UP(elf.brk_end, PAGE_SIZE);
    cur->brk_cur   = cur->brk_start;
    cur->exit_code = 0;

    return hal_enter_user(elf.entry, sp);
}

void proc_exit_current(int code) {
    if (g_current) {
        g_current->exit_code = code;
        g_current->state = PROC_ZOMBIE;
    }
}
