# 操作系统设计与分析文档（OSKernel2026）

- **赛事名称**：2026年全国大学生操作系统比赛（中西部与华南区域赛-内核实现赛）
- **队伍信息**：`[队伍ID]` / `[队伍名称]` / `[学校名称]`
- **目标平台**：QEMU `virt`（RISC-V 64 `kernel-rv` & LoongArch 64 `kernel-la`）

---

## 1. 总体设计思路

为兼顾 RISC-V 64 与 LoongArch 64 双架构的代码复用与评测稳定性，本内核采用 **“统一核心 + 硬件抽象层（HAL）”** 的分层宏内核架构：

1. **零外部依赖构建**：采用 C11 + 架构原生汇编实现，完全避免 Rust 离线 crate 缓存以及评测平台 Clone 过滤隐藏目录（如 `.cargo`）带来的构建超时风险。
2. **双架构共享 80% 以上核心逻辑**：内存分配器、进程控制块、Linux `asm-generic` 系统调用分发、无分区表 EXT4 文件系统、ELF64 装载器以及 `*_testcode.sh` 串行测试引擎均位于架构无关层。
3. **严格对齐评测协议**：内核启动后自动挂载 `drive=x0` 上的无分区表 EXT4 镜像，扫描根目录所有 `*_testcode.sh` 并严格串行执行，结束后立即触发硬件关机（RISC-V OpenSBI SRST / LoongArch ACPI GED `0x100E001C = 0x34`），确保 QEMU 快速退出不超时。

## 2. 核心子系统实现重点

### 2.1 双架构硬件抽象层（HAL）

| 子系统 | RISC-V 64 (`kernel-rv`) | LoongArch 64 (`kernel-la`) |
| :--- | :--- | :--- |
| 引导加载地址 | `0x80200000` (OpenSBI 跳转) | `0x9000000000200000` (物理 `0x00200000` + DMW0/DMW1) |
| 串口输出 | UART 16550 (`0x10000000`) | UART 16550 (`0x1FE001E0`, DMW0 非缓存访问) |
| 异常与系统调用 | `stvec` + `scause == 8` (`ecall`) | `CSR EENTRY (0xC)` + `ESTAT.Ecode == 0xB` (`syscall`) |
| 块设备总线 | VirtIO-MMIO (`0x10001000..0x10008000`, 兼容 v1/v2) | PCI ECAM (`0x20000000`) + Modern VirtIO 1.0 PCI (BAR4) |
| 关机机制 | OpenSBI SRST (`EID=0x53525354`) / SiFive Test | ACPI GED 寄存器 (`0x100E001C` 写入 `0x34`) |

### 2.2 无分区表 EXT4 文件系统

评测磁盘镜像不包含 MBR/GPT 分区表，Superblock 固定位于磁盘字节偏移 `1024` 处。本驱动实现了：
- Superblock 魔数校验（`0xEF53`）与 32B/64B Block Group Descriptor 自适应解析；
- EXT4 Extent Tree（含 `eh_depth == 0` 叶子节点与 `eh_depth > 0` 多层索引节点）与传统 12 直接块/1 级间接块的统一块号映射；
- 根目录与多级子目录遍历及任意偏移读取。

### 2.3 ELF64 加载器与 Linux 系统调用兼容层

- 解析 `PT_LOAD` 段并将 `p_filesz` 载入目标虚拟地址、清零 `[p_filesz, p_memsz)` 的 BSS 区域；
- 依据 System V ABI 在用户栈顶依次压入参数字符串、`auxv`（`AT_PHDR`/`AT_PHENT`/`AT_PHNUM`/`AT_PAGESZ`/`AT_ENTRY`/`AT_NULL`）、`envp`、`argv` 与 `argc`；
- 利用 RISC-V 64 与 LoongArch 64 均遵循 Linux `asm-generic/unistd.h` 系统调用号的特点，统一实现 `getcwd`、`chdir`、`openat`、`close`、`read`、`write`、`uname`、`brk`、`mmap`、`gettimeofday`、`clock_gettime`、`times`、`getpid`、`getppid`、`exit`/`exit_group` 等核心系统调用。

## 3. 开发中遇到的问题及解决方法

1. **LoongArch 64 QEMU VirtIO PCI BAR 未由固件预分配**
   - **现象**：直接通过 `qemu-system-loongarch64 -kernel kernel-la` 裸机启动时，无 UEFI 固件初始化 PCI BAR，读取 BAR4 为 0。
   - **解决**：在 `virtio_pci.c` 中扫描 PCI ECAM（`0x20000000`）定位 `Vendor=0x1AF4, Device=0x1001/0x1042` 后，手动向 BAR4 写入 PCI MMIO 窗口基址（`0x40000000 + (dev << 20)`）并开启 PCI Command 的 Memory Space 与 Bus Master 位。
2. **双架构交叉工具链前缀差异**
   - **现象**：不同容器/本地环境中 RISC-V 工具链可能为 `riscv64-linux-gnu-gcc` 或 `riscv64-unknown-elf-gcc`，LoongArch 工具链可能为 `loongarch64-linux-gnu-gcc` 或 `loongarch64-unknown-linux-gnu-gcc`。
   - **解决**：在根目录 `Makefile` 中增加 `command -v` 自动探测逻辑，保证在官方镜像 `zhouzhouyi/os-contest:20260510` 与本地开发机中均可一键执行 `make all`。
3. **评测平台过滤隐藏文件与运行超时风险**
   - **解决**：全仓库不使用任何隐藏目录；所有测试点严格串行执行完毕后立即调用 `hal_shutdown()`，避免 QEMU 挂起导致超时判 0 分。

## 4. AI 工具使用说明

依据大赛提交规范，现将本作品开发过程中使用的 AI 辅助工具如实披露如下：

- **所用 AI 工具名称与版本**：Google Gemini（Gemini 2026 模型）。
- **具体使用目的与环节**：
  1. **架构设计与规范核对**：对照赛事提交指南、QEMU 双架构启动命令与官方 Docker 镜像要求，梳理 HAL 抽象边界与 Makefile 规范。
  2. **驱动与文件系统原型编写**：辅助编写 RISC-V 64 VirtIO-MMIO、LoongArch 64 Modern VirtIO 1.0 PCI 枚举逻辑及无分区表 EXT4 Extent Tree 解析代码框架。
  3. **文档结构化整理**：辅助起草工程 `README.md` 与本《操作系统设计与分析文档》的框架。
- **主要提示词与交互方式**：
  - 采用“提供官方赛题规范与 QEMU 启动参数截图 -> 要求严格按双架构规范输出完整工程结构与核心源码 -> 人工在官方容器 `zhouzhouyi/os-contest:20260510` 内交叉编译并结合 `testsuits-for-oskernel` 逐项调试完善”的迭代交互方式。
  - 所有由 AI 辅助生成的代码均需经过团队成员人工审查、在官方 Docker 环境中完成双架构编译与 QEMU 实测验证后方可合入主分支。
