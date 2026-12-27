#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
INITRD="${ROOT_DIR}/dist/bsios-arm64-initramfs.cpio.gz"
KERNEL_IMG="${1:-${ROOT_DIR}/dist/Image-arm64}"

if [ ! -f "${INITRD}" ]; then
    "${ROOT_DIR}/scripts/build_image.sh"
fi

if ! command -v qemu-system-aarch64 >/dev/null 2>&1; then
    echo "qemu-system-aarch64 not found. Install via: brew install qemu"
    exit 1
fi

if [ ! -f "${KERNEL_IMG}" ]; then
    echo "Provide an ARM64 Linux kernel Image path as \$1 or place it at ${KERNEL_IMG}"
    echo "Example: ./scripts/run_qemu_arm64.sh /path/to/Image"
    exit 1
fi

qemu-system-aarch64 \
    -M virt \
    -cpu cortex-a72 \
    -m 2048 \
    -smp 4 \
    -nographic \
    -kernel "${KERNEL_IMG}" \
    -initrd "${INITRD}" \
    -append "console=ttyAMA0 rdinit=/sbin/init" \
    -device ramfb
