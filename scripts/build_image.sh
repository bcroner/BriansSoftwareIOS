#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Builds dist/bsios-arm64-initramfs.cpio.gz.
#
#   ./scripts/build_image.sh            compile if needed, then package
#   CROSS=aarch64-linux-gnu- ...        toolchain prefix (this is the default)
#   ./scripts/fetch_kernel.sh           run first to include QEMU's drivers
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DIST_DIR="${ROOT_DIR}/dist"
STAGE_DIR="${DIST_DIR}/rootfs_arm64"
BUILD_DIR="${ROOT_DIR}/build_arm64"
CROSS="${CROSS:-aarch64-linux-gnu-}"
VERSION="$(sed -n 's/^project(BriansSoftwareiOS VERSION \([0-9.]*\).*/\1/p' "${ROOT_DIR}/CMakeLists.txt")"

if command -v "${CROSS}g++" >/dev/null 2>&1; then
    cc="${CROSS}gcc" cxx="${CROSS}g++"
elif command -v zig >/dev/null 2>&1; then
    # CMake wants one word per compiler, so wrap "zig cc".
    mkdir -p "${BUILD_DIR}/zig"
    for tool in cc c++ ar ranlib; do
        target=""
        case "${tool}" in cc|c++) target="-target aarch64-linux-musl" ;; esac
        printf '#!/bin/sh\nexec zig %s %s "$@"\n' "${tool}" "${target}" > "${BUILD_DIR}/zig/${tool}"
        chmod +x "${BUILD_DIR}/zig/${tool}"
    done
    cc="${BUILD_DIR}/zig/cc" cxx="${BUILD_DIR}/zig/c++"
    set -- -DCMAKE_EXE_LINKER_FLAGS=-s -DCMAKE_AR="${BUILD_DIR}/zig/ar" -DCMAKE_RANLIB="${BUILD_DIR}/zig/ranlib"
else
    echo "[build_image] No ARM64 compiler. Install g++-aarch64-linux-gnu (Linux) or zig (macOS: brew install zig)." >&2
    exit 1
fi

echo "[build_image] Building bsios_init ${VERSION} with ${cxx}"
cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
    -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
    -DCMAKE_C_COMPILER="${cc}" -DCMAKE_CXX_COMPILER="${cxx}" \
    -DBSIOS_BUILD_SIMULATOR=OFF -DBSIOS_TARGET_ARM64=ON -DBSIOS_BUILD_TESTS=OFF "$@"
cmake --build "${BUILD_DIR}" -j "$(getconf _NPROCESSORS_ONLN)" --target bsios_init

rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}"/{sbin,etc,proc,sys,dev,tmp,var/mobile}
install -m 755 "${BUILD_DIR}/bsios_init" "${STAGE_DIR}/sbin/init"
if command -v "${CROSS}strip" >/dev/null 2>&1; then "${CROSS}strip" "${STAGE_DIR}/sbin/init"; fi
cp "${ROOT_DIR}/LICENSE" "${STAGE_DIR}/etc/LICENSE.AGPL-3.0"
cat > "${STAGE_DIR}/etc/os-release" <<EOF
NAME="BriansSoftwareiOS"
VERSION="${VERSION}"
ID=bsios
PRETTY_NAME="BriansSoftwareiOS ${VERSION} (ARM64)"
HOME_URL="https://github.com/bcroner/BriansSoftwareiOS"
EOF
if [ -f "${DIST_DIR}/modules/modules.load" ]; then
    mkdir -p "${STAGE_DIR}/lib/modules/bsios"
    cp "${DIST_DIR}"/modules/* "${STAGE_DIR}/lib/modules/bsios/"
fi

python3 "${ROOT_DIR}/scripts/make_cpio.py" "${STAGE_DIR}" "${DIST_DIR}/bsios-arm64-initramfs.cpio.gz"
