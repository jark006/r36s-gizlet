#!/bin/sh
# scripts/build.sh [OUT]
#
# Cross-compiles the RemoteOps Gizlet service and its settings program for
# aarch64-unknown-linux-gnu. The service wrapper is static; the settings
# program links the Gizlet Runtime 1 raylib (libraylib.so.600) and is loaded
# through runtime 1's gizlet-run on the device.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
out=${1:-build}
case $out in /*) ;; *) out=$root/$out ;; esac

cross=${CROSS:-aarch64-linux-gnu-}
cc=${CC:-${cross}gcc}
cflags=${CFLAGS:-"-O2 -Wall -Wextra -Wpedantic -Werror"}
lib=$root/third_party/raylib/lib/libraylib.so.600

[ -f "$lib" ] || { echo "build.sh: missing $lib" >&2; exit 1; }
[ -x "$root/vendor/remote-ops-agent-arm64-linux" ] || {
    echo "build.sh: missing vendor/remote-ops-agent-arm64-linux" >&2
    exit 1
}

mkdir -p "$out/bin"
version=$(python3 -c 'import sys,tomllib; print(tomllib.load(open(sys.argv[1],"rb"))["version"])' "$root/gizlet.toml")

# Static service entry: reads the config and execs the bundled agent.
# shellcheck disable=SC2086
$cc $cflags -std=c11 -Isrc -static \
    -o "$out/bin/remote-ops-service" src/service.c src/config.c

# Settings program: dynamically linked against runtime 1's raylib.
# shellcheck disable=SC2086
$cc $cflags -std=c11 -Isrc -isystem third_party/raylib -DRO_VERSION="\"$version\"" \
    -o "$out/bin/remote-ops-settings" src/settings.c src/config.c src/evdev.c \
    -L "$root/third_party/raylib/lib" -l:libraylib.so.600 -lm \
    -Wl,--allow-shlib-undefined

cp "$root/vendor/remote-ops-agent-arm64-linux" "$out/bin/remote-ops-agent"
chmod 0755 "$out/bin/remote-ops-service" "$out/bin/remote-ops-settings" "$out/bin/remote-ops-agent"
