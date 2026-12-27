/*
 * kernel/arch/loongarch64/entry.S
 * QEMU loongarch64 virt 直接加载 ELF 至物理地址 0x00200000。
 * 配置直接映射窗口：
 *   DMW0 (CSR 0x180) = 0x8000000000000011 (Uncached MMIO, PLV0)
 *   DMW1 (CSR 0x181) = 0x9000000000000011 (Cached RAM, PLV0)
 */
    .section .text.entry
    .globl _start
_start:
    /* 配置 DMW0 (强序非缓存 I/O 窗口) 与 DMW1 (可缓存内存窗口) */
    li.d    $t0, 0x8000000000000011
    csrwr   $t0, 0x180
    li.d    $t0, 0x9000000000000011
    csrwr   $t0, 0x181

    /* 开启分页模式 PG=1, DA=0 (CRMD CSR 0x0: bit4=PG, bit3=DA) */
    li.w    $t0, 0x000000b0
    csrwr   $t0, 0x0

    /* 跳转至高地址 DMW1 空间继续执行 */
    la.abs  $t0, _high_entry
    jirl    $zero, $t0, 0

_high_entry:
    /* 设置 64KB 内核引导栈 */
    la.abs  $sp, _boot_stack_top

    /* 清零 .bss 段 */
    la.abs  $t0, _bss_start
    la.abs  $t1, _bss_end
1:
    bgeu    $t0, $t1, 2f
    st.d    $zero, $t0, 0
    addi.d  $t0, $t0, 8
    b       1b
2:
    bl      kernel_main

_halt:
    idle    0
    b       _halt

    .section .bss.stack
    .align 12
_boot_stack:
    .space 65536
_boot_stack_top:
