#!/bin/sh
# scripts/build.sh [OUT]
#
# 为 aarch64-unknown-linux-gnu 交叉编译 C++23 的 RemoteOps Gizlet 服务与设置程序。
# 服务入口静态链接；设置程序只动态链接 Gizlet Runtime 1 的 raylib
# （libraylib.so.600），并静态链接 C++ 运行库，在设备上由 gizlet-run 加载。
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
out=${1:-build}
case $out in /*) ;; *) out=$root/$out ;; esac

cross=${CROSS:-aarch64-linux-gnu-}
cxx=${CXX:-${cross}g++}
cxxflags=${CXXFLAGS:-"-O2 -Wall -Wextra -Wpedantic -Werror"}
lib=$root/third_party/raylib/lib/libraylib.so.600

[ -f "$lib" ] || { echo "build.sh: missing $lib" >&2; exit 1; }
[ -x "$root/vendor/remote-ops-agent-arm64-linux" ] || {
    echo "build.sh: missing vendor/remote-ops-agent-arm64-linux" >&2
    exit 1
}

mkdir -p "$out/bin"
version=$(python3 -c 'import sys,tomllib; print(tomllib.load(open(sys.argv[1],"rb"))["version"])' "$root/gizlet.toml")

# 静态服务入口：读取配置后 exec 包内 agent。
# shellcheck disable=SC2086
$cxx $cxxflags -std=c++23 -Isrc -static \
    -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -o "$out/bin/remote-ops-service" src/service.cpp src/config.cpp

# 设置程序：只动态链接 Runtime 1 的 raylib。
# shellcheck disable=SC2086
$cxx $cxxflags -std=c++23 -Isrc -isystem third_party/raylib -DRO_VERSION="\"$version\"" \
    -static-libstdc++ -static-libgcc -ffunction-sections -fdata-sections \
    -Wl,--gc-sections,--as-needed \
    -o "$out/bin/remote-ops-settings" \
    src/settings.cpp src/config.cpp src/evdev.cpp src/script.cpp src/service_control.cpp \
    -L "$root/third_party/raylib/lib" -l:libraylib.so.600 -lm \
    -Wl,--allow-shlib-undefined

cp "$root/vendor/remote-ops-agent-arm64-linux" "$out/bin/remote-ops-agent"
# 远程安装辅助命令：把本地 .gzl 或商店链接转交给掌机上的 RemoteOps Installer App。
# shellcheck disable=SC2086
$cxx $cxxflags -std=c++23 -static -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -o "$out/bin/remote-ops-install" src/install_ctl.cpp
chmod 0755 "$out/bin/remote-ops-service" "$out/bin/remote-ops-settings" "$out/bin/remote-ops-agent" \
    "$out/bin/remote-ops-install"
