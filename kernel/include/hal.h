#ifndef _OSK_HAL_H_
#define _OSK_HAL_H_

#include "types.h"

/* 统一异常/系统调用上下文结构（架构层填充后传入核心分发器） */
typedef struct trap_frame {
    uint64_t regs[32];  /* 通用寄存器快照 */
    uint64_t epc;       /* 触发异常/系统调用的 PC */
    uint64_t status;    /* 处理器状态寄存器 (sstatus / prmd) */
    uint64_t cause;     /* 异常原因 (scause / estat) */
    uint64_t badv;      /* 出错虚拟地址 (stval / badv) */
} trap_frame_t;

/* 硬件抽象层初始化（串口、异常向量、时钟） */
void hal_early_init(void);

/* 串口基础输入输出 */
void hal_putchar(char c);
int  hal_getchar(void);

/* 获取单调递增微秒时间戳（基于 QEMU -rtc / 硬件计数器） */
uint64_t hal_time_us(void);

/* 内存屏障 */
void hal_mb(void);

/* 主动关机：评测要求所有测试点执行完毕后必须立即关闭 QEMU */
void hal_shutdown(void) __attribute__((noreturn));

/* 进入用户态执行指定入口与用户栈 */
int hal_enter_user(uintptr_t entry, uintptr_t user_sp);

/* 返回当前架构名称字符串（用于 uname 与日志） */
const char *hal_arch_name(void);

/* 物理地址与内核直接映射虚拟地址转换 */
uintptr_t hal_pa_to_va(uintptr_t pa);
uintptr_t hal_va_to_pa(uintptr_t va);

/* 架构无关统一异常/系统调用入口（由 trap.S 调用） */
void kernel_trap_dispatch(trap_frame_t *tf);

#endif /* _OSK_HAL_H_ */
