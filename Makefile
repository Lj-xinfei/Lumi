# ============================================================================
# 2026年全国大学生操作系统比赛（中西部与华南区域赛-内核实现赛）
# 根目录 Makefile：评测平台将自动执行 `make all`
# 目标产物：根目录 ELF 格式内核文件 `kernel-rv` (RISC-V 64) 与 `kernel-la` (LoongArch 64)
# 注意：本仓库不包含任何隐藏文件或预编译第三方二进制文件
# ============================================================================

.PHONY: all clean rv la run-rv run-la check-tools

# ---------- 自动探测 RISC-V 64 交叉编译器 ----------
RV_PREFIX ?= $(shell \
	if command -v riscv64-linux-gnu-gcc >/dev/null 2>&1; then echo riscv64-linux-gnu-; \
	elif command -v riscv64-unknown-elf-gcc >/dev/null 2>&1; then echo riscv64-unknown-elf-; \
	elif command -v riscv64-linux-musl-gcc >/dev/null 2>&1; then echo riscv64-linux-musl-; \
	else echo riscv64-linux-gnu-; fi)

# ---------- 自动探测 LoongArch 64 交叉编译器 ----------
LA_PREFIX ?= $(shell \
	if command -v loongarch64-linux-gnu-gcc >/dev/null 2>&1; then echo loongarch64-linux-gnu-; \
	elif command -v loongarch64-unknown-linux-gnu-gcc >/dev/null 2>&1; then echo loongarch64-unknown-linux-gnu-; \
	elif command -v loongarch64-linux-musl-gcc >/dev/null 2>&1; then echo loongarch64-linux-musl-; \
	else echo loongarch64-linux-gnu-; fi)

RV_CC := $(RV_PREFIX)gcc
RV_LD := $(RV_PREFIX)ld
LA_CC := $(LA_PREFIX)gcc
LA_LD := $(LA_PREFIX)ld

# ---------- 公共编译选项 ----------
INC_DIR := kernel/include
COMMON_CFLAGS := -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-parameter \
                 -ffreestanding -fno-builtin -fno-stack-protector \
                 -fno-pic -fno-pie -nostdlib -nostdinc -I$(INC_DIR)

RV_CFLAGS := $(COMMON_CFLAGS) -DARCH_RISCV64 -march=rv64gc -mabi=lp64d -mcmodel=medany
LA_CFLAGS := $(COMMON_CFLAGS) -DARCH_LOONGARCH64 -march=loongarch64 -mabi=lp64d -mcmodel=normal

RV_LDFLAGS := -nostdlib -static -z max-page-size=4096 -T kernel/arch/riscv64/linker.ld
LA_LDFLAGS := -nostdlib -static -z max-page-size=4096 -T kernel/arch/loongarch64/linker.ld

# ---------- 架构无关核心源码 ----------
CORE_C_SRCS := \
	kernel/core/main.c \
	kernel/core/kprintf.c \
	kernel/core/mm.c \
	kernel/core/proc.c \
	kernel/core/syscall.c \
	kernel/fs/ext4.c \
	kernel/loader/elf.c \
	kernel/runner/test_runner.c

# ---------- RISC-V 64 架构相关源码 ----------
RV_S_SRCS := \
	kernel/arch/riscv64/entry.S \
	kernel/arch/riscv64/trap.S

RV_C_SRCS := \
	kernel/arch/riscv64/hal_rv64.c \
	kernel/arch/riscv64/virtio_mmio.c

# ---------- LoongArch 64 架构相关源码 ----------
LA_S_SRCS := \
	kernel/arch/loongarch64/entry.S \
	kernel/arch/loongarch64/trap.S

LA_C_SRCS := \
	kernel/arch/loongarch64/hal_la64.c \
	kernel/arch/loongarch64/virtio_pci.c

# ---------- 目标文件目录 ----------
BUILD_RV := build/rv64
BUILD_LA := build/la64

RV_OBJS := \
	$(patsubst %.S,$(BUILD_RV)/%.o,$(RV_S_SRCS)) \
	$(patsubst %.c,$(BUILD_RV)/%.o,$(RV_C_SRCS)) \
	$(patsubst %.c,$(BUILD_RV)/%.o,$(CORE_C_SRCS))

LA_OBJS := \
	$(patsubst %.S,$(BUILD_LA)/%.o,$(LA_S_SRCS)) \
	$(patsubst %.c,$(BUILD_LA)/%.o,$(LA_C_SRCS)) \
	$(patsubst %.c,$(BUILD_LA)/%.o,$(CORE_C_SRCS))

# ============================================================================
# 主目标：严格满足评测要求，在根目录产出 ELF 格式的 kernel-rv 与 kernel-la
# ============================================================================
all: kernel-rv kernel-la
	@echo "[BUILD] Done: kernel-rv & kernel-la generated successfully."

rv: kernel-rv
la: kernel-la

kernel-rv: $(RV_OBJS) kernel/arch/riscv64/linker.ld
	$(RV_LD) $(RV_LDFLAGS) -o $@ $(RV_OBJS)

kernel-la: $(LA_OBJS) kernel/arch/loongarch64/linker.ld
	$(LA_LD) $(LA_LDFLAGS) -o $@ $(LA_OBJS)

$(BUILD_RV)/%.o: %.S
	@mkdir -p $(dir $@)
	$(RV_CC) $(RV_CFLAGS) -c $< -o $@

$(BUILD_RV)/%.o: %.c
	@mkdir -p $(dir $@)
	$(RV_CC) $(RV_CFLAGS) -c $< -o $@

$(BUILD_LA)/%.o: %.S
	@mkdir -p $(dir $@)
	$(LA_CC) $(LA_CFLAGS) -c $< -o $@

$(BUILD_LA)/%.o: %.c
	@mkdir -p $(dir $@)
	$(LA_CC) $(LA_CFLAGS) -c $< -o $@

# ---------- 本地快捷运行 ----------
FS_RV ?= sdcard-rv.img
FS_LA ?= sdcard-la.img

run-rv: kernel-rv
	bash scripts/run-rv.sh kernel-rv $(FS_RV)

run-la: kernel-la
	bash scripts/run-la.sh kernel-la $(FS_LA)

check-tools:
	@echo "RV_CC = $(RV_CC)"
	@echo "LA_CC = $(LA_CC)"
	@$(RV_CC) --version | head -n 1 || true
	@$(LA_CC) --version | head -n 1 || true

clean:
	rm -rf build kernel-rv kernel-la
