#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Compiles Applications/<AppName>.bsapp for this computer.
set -euo pipefail

[ "$#" -eq 1 ] || { echo "Usage: $0 <AppName>" >&2; exit 1; }
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
bundle="${root}/Applications/$1.bsapp"
[ -d "${bundle}/src" ] || { echo "No such bundle: ${bundle}" >&2; exit 1; }
if [ "$(uname -s)" = Darwin ]; then ext=dylib; else ext=so; fi
out="${bundle}/$1.${ext}"

if [ -f "${bundle}/src/lib.rs" ]; then
    rustc --edition 2021 --crate-name bsapp_plugin --crate-type cdylib -O -C panic=abort -o "${out}" "${bundle}/src/lib.rs"
elif ls "${bundle}"/src/*.swift >/dev/null 2>&1; then
    swiftc -O -parse-as-library -emit-library -module-name BsAppPlugin -import-objc-header "${root}/sdk/include/bsapp.h" -o "${out}" "${bundle}"/src/*.swift
else
    # C and C++ are built by CMake so that they share the simulator's ImGui.
    cmake -S "${root}" -B "${root}/build" -DBSIOS_BUILD_SIMULATOR=ON >/dev/null
    cmake --build "${root}/build" --target "bsapp_$1"
fi
echo "Built ${out#"${root}"/}"
