#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
git submodule update --init
if [[ ! -d .tools/esp-idf/.git ]]; then
  git clone --branch v5.5.5 --depth 1 --recursive --shallow-submodules https://github.com/espressif/esp-idf.git .tools/esp-idf
fi
export IDF_TOOLS_PATH="$root/.tools/espressif"
if [[ -x /opt/homebrew/opt/python@3.11/libexec/bin/python3 ]]; then
  export PATH="/opt/homebrew/opt/python@3.11/libexec/bin:$PATH"
fi
"$root/.tools/esp-idf/install.sh" esp32s3
python3 "$root/firmware/fetch_repos.py"
