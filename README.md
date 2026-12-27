# OSKernel2026 — 2026年全国大学生操作系统比赛（中西部与华南区域赛-内核实现赛）

- **项目名称**：`OSKernel2026-[团队简称]`
- **项目描述**：`[队伍ID]，[队伍名称]，[学校名称]`
- **目标架构**：RISC-V 64 (`kernel-rv`) & LoongArch 64 (`kernel-la`)
- **开发语言**：C11 + RISC-V / LoongArch 汇编（零第三方预编译二进制、零隐藏目录依赖）
- **演示视频（百度网盘）**：`[在此填入百度网盘分享链接]`（提取码：`[XXXX]`）

## 1. 工程目录结构

```text
OSKernel2026/
├── Makefile                    # 根目录构建脚本，执行 `make all` 生成 kernel-rv 与 kernel-la
├── Dockerfile                  # 编译与测试环境描述文件（基于 zhouzhouyi/os-contest:20260510）
├── README.md                   # 项目说明、构建运行方法与演示视频链接
├── docs/
│   └── OS设计与分析文档.md      # 操作系统设计与分析文档（含 AI 工具使用说明）
├── scripts/
│   ├── run-rv.sh               # RISC-V 64 QEMU 启动脚本（严格对齐评测命令）
│   ├── run-la.sh               # LoongArch 64 QEMU 启动脚本（严格对齐评测命令）
│   └── mk_test_ext4.sh         # 生成无分区表 EXT4 测试磁盘镜像脚本
└── kernel/
    ├── include/                # 统一内核头文件（HAL、MM、VirtIO、EXT4、ELF、PCB、Syscall）
    ├── arch/riscv64/           # RISC-V 64 启动、异常、OpenSBI/UART、VirtIO-MMIO 驱动
    ├── arch/loongarch64/       # LoongArch 64 启动、异常、UART/ACPI-GED、VirtIO-PCI 驱动
    ├── core/                   # 架构无关内核主控、kprintf、内存管理、进程管理、系统调用
    ├── fs/                     # 无分区表 EXT4 文件系统（支持 Extent Tree 与 Indirect Block）
    ├── loader/                 # ELF64 可执行文件装载器
    └── runner/                 # 根目录 *_testcode.sh 扫描与串行评测执行引擎
```

## 2. 编译与本地测试

### 2.1 使用官方评测容器编译

```bash
docker pull zhouzhouyi/os-contest:20260510
docker run --rm -it -v $(pwd):/workspace -w /workspace zhouzhouyi/os-contest:20260510 bash

# 在容器内执行根目录编译，产出 ELF 格式的 kernel-rv 与 kernel-la
make all
file kernel-rv kernel-la
```

### 2.2 制作本地 EXT4 测试盘并运行 QEMU

```bash
# 1. 下载官方测试集：https://github.com/oscomp/testsuits-for-oskernel/blob/pre-2025/
#    或使用脚本制作最小 EXT4 无分区表测试镜像：
bash scripts/mk_test_ext4.sh sdcard-rv.img

# 2. 启动 RISC-V 64 QEMU（严格对齐评测命令）
bash scripts/run-rv.sh kernel-rv sdcard-rv.img

# 3. 启动 LoongArch 64 QEMU（严格对齐评测命令）
bash scripts/run-la.sh kernel-la sdcard-la.img
```

### 2.3 官方评测 QEMU 启动参数对照

**RISC-V 64**：
```bash
qemu-system-riscv64 -machine virt -kernel kernel-rv -m 1G -nographic -smp 1 -bios default \
  -drive file=sdcard-rv.img,if=none,format=raw,id=x0 \
  -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0 -no-reboot \
  -device virtio-net-device,netdev=net -netdev user,id=net \
  -icount shift=1,align=off,sleep=off -rtc base=utc,clock=vm
```

**LoongArch 64**：
```bash
qemu-system-loongarch64 -kernel kernel-la -m 1G -nographic -smp 1 \
  -drive file=sdcard-la.img,if=none,format=raw,id=x0 \
  -device virtio-blk-pci,drive=x0,bus=virtio-mmio-bus.0 -no-reboot \
  -device virtio-net-pci,netdev=net0 \
  -netdev user,id=net0,hostfwd=tcp::5555-:5555,hostfwd=udp::5555-:5555 \
  -icount shift=1,align=off,sleep=off -rtc base=utc,clock=vm
```

## 3. GitLab 提交规范（HTTPS 协议）

> 注意：希冀评测平台内置 GitLab **仅支持 HTTPS 协议，不支持 SSH 协议**，且 Clone 时会自动过滤所有隐藏文件与目录。

```bash
git init
git add .
git commit -m "feat: initial OSKernel2026 dual-arch kernel submission"
git remote add origin https://gitlab.eduxiji.net/<团队账号>/OSKernel2026-<X>.git
git push -u origin main
```

提交前请自检：
1. 仓库根目录存在 `Makefile`，且 `make all` 能够无联网一次性生成 `kernel-rv` 和 `kernel-la`；
2. 仓库内无任何隐藏目录依赖（如 `.cargo` 等）及预编译第三方二进制；
3. 内核跑完测试点后能自动调用关机指令退出 QEMU，不出现“评测时间过长”；
4. 已在自动测试平台留下至少一次完整通过功能与性能测试的有效成绩记录。
