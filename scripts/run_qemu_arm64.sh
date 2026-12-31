#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Boots the device image in QEMU. The first run fetches a kernel and builds.
#
#   ./scripts/run_qemu_arm64.sh [--no-disk] [extra qemu options...]
#
# App data is kept in dist/data.img unless --no-disk is given.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DIST="${ROOT_DIR}/dist"
KERNEL="${KERNEL_IMG:-${DIST}/Image-arm64}"
INITRD="${DIST}/bsios-arm64-initramfs.cpio.gz"

command -v qemu-system-aarch64 >/dev/null 2>&1 || {
    echo "qemu-system-aarch64 not found. macOS: brew install qemu. Debian/Ubuntu: apt install qemu-system-arm" >&2
    exit 1
}
disk=1
if [ "${1:-}" = "--no-disk" ]; then disk=0; shift; fi

if [ ! -f "${KERNEL}" ]; then "${ROOT_DIR}/scripts/fetch_kernel.sh"; rm -f "${INITRD}"; fi
[ -f "${INITRD}" ] || "${ROOT_DIR}/scripts/build_image.sh"

cmdline="console=ttyAMA0 rdinit=/sbin/init loglevel=${BSIOS_LOGLEVEL:-4} panic=10 bsios.time=$(date +%s)"
# 10.0.2.2 is this computer as the phone sees it, where the watch's QEMU listens.
cmdline="${cmdline} bsios.watch=${BSIOS_WATCH:-10.0.2.2}"
args=()
if [ "${disk}" = 1 ]; then
    mkfs="$(command -v mkfs.ext4 || ls /opt/homebrew/opt/e2fsprogs/sbin/mkfs.ext4 /usr/local/opt/e2fsprogs/sbin/mkfs.ext4 /sbin/mkfs.ext4 2>/dev/null | head -1 || true)"
    if [ ! -f "${DIST}/data.img" ] && [ -n "${mkfs}" ]; then
        dd if=/dev/zero of="${DIST}/data.img" bs=1048576 count=0 seek=256 2>/dev/null
        "${mkfs}" -q -F "${DIST}/data.img"
    fi
    if [ -f "${DIST}/data.img" ]; then
        args+=(-drive "file=${DIST}/data.img,format=raw,if=none,id=data" -device virtio-blk-pci,drive=data)
        cmdline="${cmdline} bsios.data=/dev/vda"
    else
        echo "[run_qemu] mkfs.ext4 not found (macOS: brew install e2fsprogs), so app data will not be kept."
    fi
fi

# Hardware acceleration where the host is ARM64 too.
cpu=(-cpu cortex-a72)
case "$(uname -s)-$(uname -m)" in
    Darwin-arm64) cpu=(-accel hvf -cpu host) ;;
    Linux-aarch64) [ -w /dev/kvm ] && cpu=(-accel kvm -cpu host) ;;
esac

exec qemu-system-aarch64 -M virt "${cpu[@]}" -smp 2 -m 1024 \
    -kernel "${KERNEL}" -initrd "${INITRD}" -append "${cmdline}" \
    -device virtio-gpu-pci,xres=400,yres=852 -device virtio-tablet-pci -device virtio-keyboard-pci \
    -netdev user,id=net0 -device virtio-net-pci,netdev=net0 \
    -serial mon:stdio ${args[@]+"${args[@]}"} "$@"
