#!/usr/bin/env bash
set -euo pipefail

OS_FILE="${1:-kernel-rv}"
FS_IMG="${2:-sdcard-rv.img}"
MEM="${MEM:-1G}"
SMP="${SMP:-1}"

if [[ ! -f "$OS_FILE" ]]; then
    echo "Error: $OS_FILE not found. Run 'make all' first." >&2
    exit 1
fi

EXTRA_DISK=()
if [[ -f "disk.img" ]]; then
    EXTRA_DISK=(-drive "file=disk.img,if=none,format=raw,id=x1" -device "virtio-blk-device,drive=x1,bus=virtio-mmio-bus.1")
fi

exec qemu-system-riscv64 \
    -machine virt \
    -kernel "$OS_FILE" \
    -m "$MEM" \
    -nographic \
    -smp "$SMP" \
    -bios default \
    -drive "file=$FS_IMG,if=none,format=raw,id=x0" \
    -device "virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0" \
    -no-reboot \
    -device "virtio-net-device,netdev=net" \
    -netdev "user,id=net" \
    -icount "shift=1,align=off,sleep=off" \
    -rtc "base=utc,clock=vm" \
    "${EXTRA_DISK[@]}"
