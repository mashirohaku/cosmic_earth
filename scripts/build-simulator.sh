#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root/firmware"
mkdir -p simu/dependencies
for dep in M5GFX mooncake mooncake_log ArduinoJson; do
  if [[ ! -d "components/$dep" ]]; then
    echo "依存関係がありません。scripts/setup.sh を実行してください: $dep" >&2
    exit 1
  fi
  if [[ ! -e "simu/dependencies/$dep" && ! -L "simu/dependencies/$dep" ]]; then
    ln -s "../../components/$dep" "simu/dependencies/$dep"
  fi
done
cmake -S simu -B simu/build
cmake --build simu/build --parallel 4
