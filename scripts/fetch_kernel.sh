#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Downloads an unmodified Ubuntu ARM64 kernel for QEMU, plus the few drivers it
# ships as modules, into dist/. Both packages are checked against fixed hashes.
# Needs: curl, ar, tar, zstd.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DIST_DIR="${ROOT_DIR}/dist"
CACHE_DIR="${DIST_DIR}/kernel-cache"
KVER="6.8.0-31-generic"
BASE_URL="${KERNEL_MIRROR:-http://ports.ubuntu.com/ubuntu-ports}/pool/main/l/linux"

for tool in curl ar tar zstd; do
    command -v "${tool}" >/dev/null 2>&1 || { echo "[fetch_kernel] Missing tool: ${tool}" >&2; exit 1; }
done
sha256() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }

fetch() { # name sha256
    local file="$1_6.8.0-31.31_arm64.deb"
    if [ ! -f "${CACHE_DIR}/${file}" ] || [ "$(sha256 "${CACHE_DIR}/${file}")" != "$2" ]; then
        echo "[fetch_kernel] Downloading ${file}"
        curl -fL --retry 3 -o "${CACHE_DIR}/${file}.part" "${BASE_URL}/${file}"
        [ "$(sha256 "${CACHE_DIR}/${file}.part")" = "$2" ] || { echo "[fetch_kernel] ${file}: wrong checksum" >&2; exit 1; }
        mv "${CACHE_DIR}/${file}.part" "${CACHE_DIR}/${file}"
    fi
    DEB="${CACHE_DIR}/${file}"
}
unpack() { # deb member... : data.tar may be plain, .xz or .zst
    local deb="$1" data; shift
    data="$(ar t "${deb}" | tr -d '\r' | grep '^data\.tar')"
    case "${data%/}" in
        *.zst) ar p "${deb}" "${data}" | zstd -dc ;;
        *.xz) ar p "${deb}" "${data}" | xz -dc ;;
        *) ar p "${deb}" "${data}" ;;
    esac | tar -xf - -C "${WORK}" "$@"
}

mkdir -p "${CACHE_DIR}" "${DIST_DIR}/modules"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

fetch "linux-image-unsigned-${KVER}" 370c09d374978f7bd6b157adc8dfae9b4498d9a4ae24aa8068000f0c61a0273e
unpack "${DEB}" "./boot/vmlinuz-${KVER}"
gzip -dc "${WORK}/boot/vmlinuz-${KVER}" > "${DIST_DIR}/Image-arm64"

fetch "linux-modules-${KVER}" 9586c56b4c20b61edad5c9d871ef9f83cd1a8575f2d31a589b7f110e60fe1016
MODULES="drivers/virtio/virtio_dma_buf drivers/gpu/drm/virtio/virtio-gpu drivers/virtio/virtio_input"
rm -f "${DIST_DIR}"/modules/*
for m in ${MODULES}; do # in load order
    path="./lib/modules/${KVER}/kernel/${m}.ko.zst"
    unpack "${DEB}" "${path}"
    name="$(basename "${m}").ko"
    zstd -dqc "${WORK}/${path}" > "${DIST_DIR}/modules/${name}"
    echo "${name}" >> "${DIST_DIR}/modules/modules.load"
done
echo "[fetch_kernel] Ready: dist/Image-arm64 and $(wc -l < "${DIST_DIR}/modules/modules.load" | tr -d ' ') modules. Now run scripts/build_image.sh"
