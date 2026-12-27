/*
 * kernel/arch/riscv64/entry.S
 * OpenSBI 默认将内核加载至 0x80200000 并在 S-mode 跳转至 _start。
 */
    .section .text.entry
    .globl _start
_start:
    /* 仅允许主核 (hartid == 0) 继续引导，从核休眠等待 */
    bnez a0, _secondary_park

    /* 设置 64KB 内核引导栈 */
    la sp, _boot_stack_top

    /* 清零 .bss 段 */
    la t0, _bss_start
    la t1, _bss_end
1:
    bgeu t0, t1, 2f
    sd zero, 0(t0)
    addi t0, t0, 8
    j 1b
2:
    call kernel_main

_secondary_park:
    wfi
    j _secondary_park

    .section .bss.stack
    .align 12
_boot_stack:
    .space 65536
_boot_stack_top:
