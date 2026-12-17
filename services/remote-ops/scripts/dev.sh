#!/bin/sh
# scripts/dev.sh {build|package|test|run}
#
#   build    cross-compile the service and settings binaries into build/
#   package  build and write the .gzl package into dist/
#   test     host config tests, cross build, package and package verification
#   run      fails: a Gizlet service has no screen of its own
set -eu
cd "$(dirname "$0")/.."
mode=${1:-}
[ $# -eq 0 ] || shift

case $mode in
build)
    exec ./scripts/build.sh "$@"
    ;;
package)
    for target in "$@"; do
        if [ "$target" != aarch64-unknown-linux-gnu ]; then
            echo "dev.sh: no $target package: this service runs on Gizlet OS (aarch64-unknown-linux-gnu) only" >&2
            exit 1
        fi
    done
    exec ./scripts/package.sh
    ;;
test)
    exec ./scripts/test.sh
    ;;
run)
    echo "dev.sh: RemoteOps is a background service with no screen. Install dist/*.gzl on the handheld with 'gizlet install', then open Services -> RemoteOps Agent (or run 'gizlet start io.github.jark006.remote-ops' over SSH) to open its settings." >&2
    exit 1
    ;;
*)
    echo "usage: scripts/dev.sh {build|package|test|run}" >&2
    exit 2
    ;;
esac
