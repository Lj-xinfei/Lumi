#!/usr/bin/env bash
# 生成无分区表的 EXT4 测试镜像，用于本地验证 VirtIO + EXT4 + 测试脚本扫描器
set -euo pipefail

OUT_IMG="${1:-sdcard-rv.img}"
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

cat > "$TMP_DIR/basic_testcode.sh" << 'EOF'
echo "#### OS COMP TEST GROUP START basic ####"
echo "Hello from OSKernel2026 EXT4 test runner!"
echo "#### OS COMP TEST GROUP END basic ####"
EOF
chmod +x "$TMP_DIR/basic_testcode.sh"

dd if=/dev/zero of="$OUT_IMG" bs=1M count=32 status=none
mkfs.ext4 -F -d "$TMP_DIR" -L "oscomp" "$OUT_IMG" >/dev/null
echo "Created raw EXT4 test image (no partition table): $OUT_IMG"
