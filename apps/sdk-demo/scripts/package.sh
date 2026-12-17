#!/bin/sh
# 构建 aarch64 目标并生成 dist/*.gzl。
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
./scripts/build.sh aarch64 >/dev/null
python3 scripts/pack.py
