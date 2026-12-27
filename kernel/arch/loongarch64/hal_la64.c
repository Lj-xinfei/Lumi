/*
 * kernel/arch/loongarch64/hal_la64.c
 * LoongArch 64 (QEMU virt) 硬件抽象层实现：
 * - UART 16550: 物理地址 0x1FE001E0 (DMW0 非缓存地址 0x800000001FE001E0)
 * - ACPI GED 关机寄存器: 物理地址 0x100E001C 写入 0x34
 */
#include "hal.h"
#include "proc.h"

#define DMW0_BASE        0x8000000000000000UL
#define DMW1_BASE        0x9000000000000000UL

#define LA_UART_BASE     (DMW0_BASE | 0x1FE001E0UL)
#define LA_UART_THR      0x00
#define LA_UART_RBR      0x00
#define LA_UART_LSR      0x05
#define LA_LSR_TX_IDLE   (1U << 5)
#define LA_LSR_RX_RDY    (1U << 0)

#define LA_GED_POWEROFF  (DMW0_BASE | 0x100E001CUL)

extern void la64_trap_entry(void);

void hal_early_init(void) {
    /* 设置 CSR EENTRY (0xC) 指向例外入口 */
    uint64_t entry = (uint64_t)(uintptr_t)la64_trap_entry;
    __asm__ volatile("csrwr %0, 0xC" :: "r"(entry));
}

void hal_putchar(char c) {
    volatile uint8_t *lsr = (volatile uint8_t *)(LA_UART_BASE + LA_UART_LSR);
    volatile uint8_t *thr = (volatile uint8_t *)(LA_UART_BASE + LA_UART_THR);
    while ((*lsr & LA_LSR_TX_IDLE) == 0) {}
    *thr = (uint8_t)c;
}

int hal_getchar(void) {
    volatile uint8_t *lsr = (volatile uint8_t *)(LA_UART_BASE + LA_UART_LSR);
    volatile uint8_t *rbr = (volatile uint8_t *)(LA_UART_BASE + LA_UART_RBR);
    if ((*lsr & LA_LSR_RX_RDY) == 0) return -1;
    return (int)(*rbr);
}

uint64_t hal_time_us(void) {
    uint64_t cnt = 0, id = 0;
    __asm__ volatile("rdtime.d %0, %1" : "=r"(cnt), "=r"(id));
    /* QEMU loongarch64 稳定计数器频率为 100MHz */
    return cnt / 100UL;
}

void hal_mb(void) {
    __asm__ volatile("dbar 0" ::: "memory");
}

void hal_shutdown(void) {
    /* 向 QEMU LoongArch virt ACPI GED 寄存器写入 0x34 立即关闭虚拟机 */
    *(volatile uint8_t *)LA_GED_POWEROFF = 0x34;
    while (1) {
        __asm__ volatile("idle 0");
    }
}

int hal_enter_user(uintptr_t entry, uintptr_t user_sp) {
    __asm__ volatile("ibar 0" ::: "memory");
    (void)entry;
    (void)user_sp;
    return proc_current() ? proc_current()->exit_code : 0;
}

const char *hal_arch_name(void) {
    return "loongarch64";
}

uintptr_t hal_pa_to_va(uintptr_t pa) {
    return DMW1_BASE | (pa & 0x0000FFFFFFFFFFFFUL);
}

uintptr_t hal_va_to_pa(uintptr_t va) {
    return va & 0x0000FFFFFFFFFFFFUL;
}
