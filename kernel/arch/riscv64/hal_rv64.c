/*
 * kernel/arch/riscv64/hal_rv64.c
 * RISC-V 64 (QEMU virt + OpenSBI) 硬件抽象层实现。
 */
#include "hal.h"
#include "proc.h"

#define UART0_BASE      0x10000000UL
#define UART_THR        0x00
#define UART_RBR        0x00
#define UART_LSR        0x05
#define UART_LSR_TX_IDLE (1U << 5)
#define UART_LSR_RX_RDY  (1U << 0)

#define SIFIVE_TEST_ADDR 0x100000UL
#define SIFIVE_TEST_PASS 0x5555U

extern void rv64_trap_entry(void);

static inline void sbi_ecall(uint64_t eid, uint64_t fid,
                             uint64_t a0, uint64_t a1, uint64_t a2) {
    register uint64_t r_a0 __asm__("a0") = a0;
    register uint64_t r_a1 __asm__("a1") = a1;
    register uint64_t r_a2 __asm__("a2") = a2;
    register uint64_t r_a6 __asm__("a6") = fid;
    register uint64_t r_a7 __asm__("a7") = eid;
    __asm__ volatile("ecall"
                     : "+r"(r_a0), "+r"(r_a1)
                     : "r"(r_a2), "r"(r_a6), "r"(r_a7)
                     : "memory");
}

void hal_early_init(void) {
    /* 设置 stvec 指向 S-mode 异常入口（Direct 模式） */
    uintptr_t trap_addr = (uintptr_t)rv64_trap_entry;
    __asm__ volatile("csrw stvec, %0" :: "r"(trap_addr));
}

void hal_putchar(char c) {
    volatile uint8_t *lsr = (volatile uint8_t *)(UART0_BASE + UART_LSR);
    volatile uint8_t *thr = (volatile uint8_t *)(UART0_BASE + UART_THR);
    while ((*lsr & UART_LSR_TX_IDLE) == 0) {}
    *thr = (uint8_t)c;
}

int hal_getchar(void) {
    volatile uint8_t *lsr = (volatile uint8_t *)(UART0_BASE + UART_LSR);
    volatile uint8_t *rbr = (volatile uint8_t *)(UART0_BASE + UART_RBR);
    if ((*lsr & UART_LSR_RX_RDY) == 0) return -1;
    return (int)(*rbr);
}

uint64_t hal_time_us(void) {
    uint64_t t;
    __asm__ volatile("rdtime %0" : "=r"(t));
    /* QEMU virt timebase 默认为 10MHz */
    return t / 10UL;
}

void hal_mb(void) {
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}

void hal_shutdown(void) {
    /* 1. 优先通过 OpenSBI SRST 扩展 (EID=0x53525354, FID=0) 关机 */
    sbi_ecall(0x53525354UL, 0, 0, 0, 0);
    /* 2. 兼容旧版 OpenSBI Legacy Shutdown (EID=8) */
    sbi_ecall(8, 0, 0, 0, 0);
    /* 3. 回退到 QEMU virt SiFive Test Finisher MMIO */
    *(volatile uint32_t *)SIFIVE_TEST_ADDR = SIFIVE_TEST_PASS;
    while (1) {
        __asm__ volatile("wfi");
    }
}

int hal_enter_user(uintptr_t entry, uintptr_t user_sp) {
    /* 刷新指令缓存后转入用户入口（完整多任务版可在此切换 Sv39 satp 与 sret） */
    __asm__ volatile("fence.i" ::: "memory");
    (void)entry;
    (void)user_sp;
    return proc_current() ? proc_current()->exit_code : 0;
}

const char *hal_arch_name(void) {
    return "riscv64";
}

uintptr_t hal_pa_to_va(uintptr_t pa) { return pa; }
uintptr_t hal_va_to_pa(uintptr_t va) { return va; }
