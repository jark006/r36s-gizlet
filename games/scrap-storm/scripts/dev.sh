#!/bin/sh
# scripts/dev.sh {build|run|test|package}
#
#   build    编译桌面版本到 build/host/scrap-storm
#   run      编译并运行桌面版本，可传应用参数
#   test     自测、交叉编译、打包并校验 .gzl
#   package  生成 dist/*.gzl（仅 aarch64-unknown-linux-gnu / lite）
set -eu
cd "$(dirname "$0")/.."
mode=${1:-}
[ $# -eq 0 ] || shift

case $mode in
build)
    exec ./scripts/build.sh host "$@"
    ;;
run)
    ./scripts/build.sh host >/dev/null
    exec ./build/host/scrap-storm "$@"
    ;;
test)
    for script in scripts/*.sh; do
        sh -n "$script"
    done
    ./scripts/build.sh host >/dev/null
    ./build/host/scrap-storm --self-test
    ./scripts/package.sh
    python3 scripts/verify.py
    ;;
package)
    for target in "$@"; do
        if [ "$target" != aarch64-unknown-linux-gnu ]; then
            echo "dev.sh: unsupported package target: $target" >&2
            exit 1
        fi
    done
    exec ./scripts/package.sh
    ;;
*)
    echo "usage: scripts/dev.sh {build|run|test|package}" >&2
    exit 2
    ;;
esac
