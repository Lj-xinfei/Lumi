/*
 * kernel/core/main.c
 * 架构无关内核主入口：初始化 HAL -> 物理内存 -> 进程子系统 -> VirtIO 块设备 -> EXT4
 * -> 自动扫描并串行运行根目录 *_testcode.sh -> 主动关机退出 QEMU。
 */
#include "types.h"
#include "hal.h"
#include "kprintf.h"
#include "mm.h"
#include "virtio.h"
#include "ext4.h"
#include "proc.h"
#include "runner.h"

extern char _kernel_end[];

/* 预留 64MB 内核管理堆用于页帧分配、EXT4 缓存与 ELF 装载 */
#define KERNEL_HEAP_BYTES (64UL * 1024UL * 1024UL)

void kernel_main(void) {
    hal_early_init();

    kprintf("[OSKernel2026] Booting on %s...\n", hal_arch_name());

    uintptr_t heap_start = ALIGN_UP((uintptr_t)_kernel_end, PAGE_SIZE);
    mm_init(heap_start, KERNEL_HEAP_BYTES);
    kprintf("[OSKernel2026] Memory initialized: heap @ 0x%lx (%lu MB)\n",
            heap_start, (unsigned long)(KERNEL_HEAP_BYTES >> 20));

    proc_init();

    if (virtio_blk_init() != 0) {
        kprintf("[OSKernel2026] Warning: VirtIO block device not detected, shutting down.\n");
        hal_shutdown();
    }
    kprintf("[OSKernel2026] VirtIO-blk ready: %llu sectors\n",
            (unsigned long long)virtio_blk_capacity());

    if (ext4_mount() != 0) {
        kprintf("[OSKernel2026] Error: failed to mount raw EXT4 filesystem on drive x0.\n");
        hal_shutdown();
    }

    /* 扫描根目录 *_testcode.sh 并串行执行所有测试点 */
    test_runner_execute_all();

    kprintf("[OSKernel2026] All test points finished. Powering off...\n");
    hal_shutdown();
}
