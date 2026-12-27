#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DIST_DIR="${ROOT_DIR}/dist"
STAGE_DIR="${DIST_DIR}/rootfs_arm64"
BUILD_ARM64_DIR="${ROOT_DIR}/build_arm64"

mkdir -p "${DIST_DIR}"
rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}"/{bin,sbin,etc,proc,sys,dev,tmp,var/mobile/sandbox_root,Applications}

cp "${ROOT_DIR}/LICENSE" "${STAGE_DIR}/etc/LICENSE.AGPL-3.0"
cat << 'ISSUE' > "${STAGE_DIR}/etc/os-release"
NAME="BriansSoftwareIOS"
VERSION="0.9.0"
ID=bsios
PRETTY_NAME="BriansSoftwareIOS 0.9.0 (ARM64 Clean-Room)"
HOME_URL="https://github.com"
ISSUE

if [ -f "${BUILD_ARM64_DIR}/bsios_init" ]; then
    echo "[build_image] Packaging prebuilt ARM64 bsios_init..."
    cp "${BUILD_ARM64_DIR}/bsios_init" "${STAGE_DIR}/sbin/init"
    chmod +x "${STAGE_DIR}/sbin/init"
elif command -v aarch64-linux-gnu-g++ >/dev/null 2>&1; then
    echo "[build_image] Cross-compiling static ARM64 binaries with aarch64-linux-gnu-g++..."
    cmake -S "${ROOT_DIR}" -B "${BUILD_ARM64_DIR}" \
        -DCMAKE_SYSTEM_NAME=Linux \
        -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
        -DCMAKE_CXX_COMPILER=aarch64-linux-gnu-g++ \
        -DCMAKE_EXE_LINKER_FLAGS="-static" \
        -DBSIOS_BUILD_SIMULATOR=OFF \
        -DBSIOS_TARGET_ARM64=ON
    cmake --build "${BUILD_ARM64_DIR}" -j
    cp "${BUILD_ARM64_DIR}/bsios_init" "${STAGE_DIR}/sbin/init"
    chmod +x "${STAGE_DIR}/sbin/init"
elif command -v zig >/dev/null 2>&1; then
    echo "[build_image] Cross-compiling ARM64 init with zig c++..."
    zig c++ -target aarch64-linux-musl -std=c++20 -O2 \
        -I"${ROOT_DIR}/kernel/include" \
        -I"${ROOT_DIR}/compositor/include" \
        -I"${ROOT_DIR}/frameworks/FoundationClean/include" \
        "${ROOT_DIR}/kernel/src/hal_arm64.cpp" \
        "${ROOT_DIR}/kernel/src/arm64_init.cpp" \
        "${ROOT_DIR}/compositor/src/shell.cpp" \
        "${ROOT_DIR}/frameworks/FoundationClean/src/foundationclean.cpp" \
        -o "${STAGE_DIR}/sbin/init"
    chmod +x "${STAGE_DIR}/sbin/init"
else
    echo "[build_image] No ARM64 cross-compiler detected; packaging rootfs skeleton + source manifest."
    cat << 'STUB' > "${STAGE_DIR}/sbin/init"
#!/bin/sh
echo "BriansSoftwareIOS v0.9.0 ARM64 RootFS Skeleton Ready"
exec /bin/sh
STUB
    chmod +x "${STAGE_DIR}/sbin/init"
fi

python3 - "${STAGE_DIR}" "${DIST_DIR}/bsios-arm64-initramfs.cpio.gz" << 'PYEOF'
import gzip
import os
import stat
import sys

stage_dir = sys.argv[1]
out_path = sys.argv[2]

entries = []
for root, dirs, files in os.walk(stage_dir):
    dirs.sort()
    files.sort()
    for name in dirs + files:
        full = os.path.join(root, name)
        rel = os.path.relpath(full, stage_dir)
        entries.append((rel, full))

with gzip.open(out_path, "wb") as gz:
    ino = 1
    for rel, full in entries:
        st = os.lstat(full)
        is_dir = stat.S_ISDIR(st.st_mode)
        mode = (0o040755 if is_dir else 0o100755)
        data = b"" if is_dir else open(full, "rb").read()
        name_bytes = rel.encode("utf-8") + b"\x00"
        header = (
            f"070701{ino:08x}{mode:08x}{0:08x}{0:08x}"
            f"{(2 if is_dir else 1):08x}{int(st.st_mtime):08x}{len(data):08x}"
            f"{0:08x}{0:08x}{0:08x}{0:08x}{len(name_bytes):08x}{0:08x}"
        ).encode("ascii")
        gz.write(header + name_bytes)
        pad_name = (4 - ((110 + len(name_bytes)) % 4)) % 4
        gz.write(b"\x00" * pad_name)
        if data:
            gz.write(data)
            pad_data = (4 - (len(data) % 4)) % 4
            gz.write(b"\x00" * pad_data)
        ino += 1

    trailer = b"TRAILER!!!\x00"
    header = (
        f"070701{ino:08x}{0:08x}{0:08x}{0:08x}"
        f"{1:08x}{0:08x}{0:08x}"
        f"{0:08x}{0:08x}{0:08x}{0:08x}{len(trailer):08x}{0:08x}"
    ).encode("ascii")
    gz.write(header + trailer)
    pad_t = (4 - ((110 + len(trailer)) % 4)) % 4
    gz.write(b"\x00" * pad_t)

print(f"[build_image] Wrote {out_path} ({os.path.getsize(out_path)} bytes)")
PYEOF
