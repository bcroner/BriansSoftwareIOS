#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 3 ]; then
    echo "Usage: $0 <c|cpp|rust|swift> <AppName> <com.example.bundleid>"
    exit 1
fi

LANG="$1"
APP_NAME="$2"
BUNDLE_ID="$3"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TARGET_DIR="${ROOT_DIR}/Applications/${APP_NAME}.bsapp"

mkdir -p "${TARGET_DIR}/src"

case "${LANG}" in
    c)
        sed -e "s/__APP_NAME__/${APP_NAME}/g" -e "s/__BUNDLE_ID__/${BUNDLE_ID}/g" \
            "${ROOT_DIR}/sdk/templates/c/plugin.c" > "${TARGET_DIR}/src/plugin.c"
        ;;
    cpp)
        sed -e "s/__APP_NAME__/${APP_NAME}/g" -e "s/__BUNDLE_ID__/${BUNDLE_ID}/g" \
            "${ROOT_DIR}/sdk/templates/cpp/plugin.cpp" > "${TARGET_DIR}/src/plugin.cpp"
        ;;
    rust)
        sed -e "s/__APP_NAME__/${APP_NAME}/g" -e "s/__BUNDLE_ID__/${BUNDLE_ID}/g" \
            "${ROOT_DIR}/sdk/templates/rust/lib.rs" > "${TARGET_DIR}/src/lib.rs"
        ;;
    swift)
        sed -e "s/__APP_NAME__/${APP_NAME}/g" -e "s/__BUNDLE_ID__/${BUNDLE_ID}/g" \
            "${ROOT_DIR}/sdk/templates/swift/Plugin.swift" > "${TARGET_DIR}/src/Plugin.swift"
        ;;
    *)
        echo "Unsupported template language: ${LANG} (expected c, cpp, rust, or swift)"
        exit 1
        ;;
esac

echo "[new_bsapp] Created ${TARGET_DIR} (${LANG}) for bundle ${BUNDLE_ID}"
