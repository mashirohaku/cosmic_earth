#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
python3.11 -m venv "$root/.tools/gcn-venv"
"$root/.tools/gcn-venv/bin/python" -m pip install 'gcn-kafka==0.3.4'
