#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
if [ $# -eq 0 ]; then
    set -- aarch64-unknown-linux-gnu wasm32-unknown-emscripten
fi
for target in "$@"; do
    case $target in
    aarch64-unknown-linux-gnu) ./scripts/build.sh aarch64 >/dev/null ;;
    wasm32-unknown-emscripten) ./scripts/build.sh web >/dev/null ;;
    *) echo "未声明的 package target: $target" >&2; exit 2 ;;
    esac
done
python3 scripts/pack.py "$@"
