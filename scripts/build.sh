#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
export IDF_TOOLS_PATH="$root/.tools/espressif"
if [[ -x /opt/homebrew/opt/python@3.11/libexec/bin/python3 ]]; then
  export PATH="/opt/homebrew/opt/python@3.11/libexec/bin:$PATH"
fi
if [[ ! -f "$root/.tools/esp-idf/export.sh" ]]; then
  echo "ESP-IDF がありません。scripts/setup.sh を実行してください。" >&2
  exit 1
fi
source "$root/.tools/esp-idf/export.sh"
cd "$root/firmware"
if ! git apply --reverse --check "$root/patches/01_cosmic_earth.patch" 2>/dev/null; then
  git apply --check "$root/patches/01_cosmic_earth.patch"
  git apply "$root/patches/01_cosmic_earth.patch"
fi
idf.py -DIDF_TARGET=esp32s3 build
