# ============================================================================
# OSKernel2026 编译与评测环境 Dockerfile
# 与官方评测镜像 zhouzhouyi/os-contest:20260510 保持一致
# 若在无外网环境构建，可直接 `docker pull zhouzhouyi/os-contest:20260510`
# ============================================================================
FROM zhouzhouyi/os-contest:20260510

LABEL maintainer="OSKernel2026 Team"
LABEL description="2026 OS Central/West & South China Regional Contest Kernel Build Env"

WORKDIR /workspace

# 验证双架构工具链与 QEMU 模拟器可用性
RUN make --version && \
    (riscv64-linux-gnu-gcc --version || riscv64-unknown-elf-gcc --version) && \
    (loongarch64-linux-gnu-gcc --version || loongarch64-unknown-linux-gnu-gcc --version || true) && \
    qemu-system-riscv64 --version && \
    qemu-system-loongarch64 --version

COPY . /workspace

# 默认构建双架构 ELF 内核产物 kernel-rv 与 kernel-la
RUN make all

CMD ["/bin/bash"]
