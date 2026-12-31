#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
set -euo pipefail

if [ "$#" -ne 3 ]; then
    echo "Usage: $0 <c|cpp|rust|swift> <AppName> <com.example.bundleid>" >&2
    exit 1
fi

lang="$1" app_name="$2" bundle_id="$3"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
target="${root}/Applications/${app_name}.bsapp"

# These also end up in sed expressions and source strings.
[[ "${app_name}" =~ ^[A-Za-z][A-Za-z0-9_-]{0,30}$ ]] || { echo "App name: letters, digits, - and _ only, starting with a letter." >&2; exit 1; }
[[ "${bundle_id}" =~ ^[A-Za-z0-9_-]+(\.[A-Za-z0-9_-]+)+$ ]] || { echo "Bundle id must look like com.example.app" >&2; exit 1; }
[ ! -e "${target}" ] || { echo "${target} already exists." >&2; exit 1; }

case "${lang}" in
    c) file="plugin.c" ;;
    cpp) file="plugin.cpp" ;;
    rust) file="lib.rs" ;;
    swift) file="Plugin.swift" ;;
    *) echo "Unsupported language: ${lang} (expected c, cpp, rust or swift)" >&2; exit 1 ;;
esac

mkdir -p "${target}/src"
sed -e "s/__APP_NAME__/${app_name}/g" -e "s/__BUNDLE_ID__/${bundle_id}/g" "${root}/sdk/templates/${lang}/${file}" > "${target}/src/${file}"
cat > "${target}/Manifest.json" <<EOF
{
  "bundle_id": "${bundle_id}",
  "display_name": "${app_name}",
  "version": "1.0.0",
  "entitlements": []
}
EOF
echo "Created Applications/${app_name}.bsapp"
echo "Next: ./scripts/build_bsapp.sh ${app_name}, then tap Scan in OpenStore."
