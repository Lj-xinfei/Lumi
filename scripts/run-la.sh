#!/usr/bin/env bash
set -euo pipefail

OS_FILE="${1:-kernel-la}"
FS_IMG="${2:-sdcard-la.img}"
MEM="${MEM:-1G}"
SMP="${SMP:-1}"

if [[ ! -f "$OS_FILE" ]]; then
    echo "Error: $OS_FILE not found. Run 'make all' first." >&2
    exit 1
fi

EXTRA_DISK=()
if [[ -f "disk-la.img" ]]; then
    EXTRA_DISK=(-drive "file=disk-la.img,if=none,format=raw,id=x1" -device "virtio-blk-pci,drive=x1")
fi

exec qemu-system-loongarch64 \
    -kernel "$OS_FILE" \
    -m "$MEM" \
    -nographic \
    -smp "$SMP" \
    -drive "file=$FS_IMG,if=none,format=raw,id=x0" \
    -device "virtio-blk-pci,drive=x0" \
    -no-reboot \
    -device "virtio-net-pci,netdev=net0" \
    -netdev "user,id=net0,hostfwd=tcp::5555-:5555,hostfwd=udp::5555-:5555" \
    -icount "shift=1,align=off,sleep=off" \
    -rtc "base=utc,clock=vm" \
    "${EXTRA_DISK[@]}"
