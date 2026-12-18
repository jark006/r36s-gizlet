#!/bin/sh
# scripts/build.sh [host|aarch64]
#
# host: 编译桌面版本到 build/host/remote-ops-installer（依赖宿主 raylib）。
# aarch64: 交叉编译 Gizlet OS 版本到 build/aarch64/remote-ops-installer（动态链接 Runtime 1 raylib）。
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

case ${1:-host} in
host)
    target=host
    sdk_target=host
    triple=x86_64-unknown-linux-gnu
    cross=
    define=
    ;;
aarch64|aarch64-unknown-linux-gnu)
    target=aarch64
    sdk_target=aarch64
    triple=aarch64-unknown-linux-gnu
    cross=aarch64-linux-gnu-
    define="-DGIZLET_DEVICE_BUILD=1"
    ;;
*)
    echo "usage: scripts/build.sh [host|aarch64]" >&2
    exit 2
    ;;
esac

sdk=${GIZLET_SDK_DIR:-$root/../../sdk}
[ -f "$sdk/include/gizlet/gizlet.hpp" ] || {
    echo "build.sh: missing Gizlet SDK at $sdk; set GIZLET_SDK_DIR" >&2
    exit 1
}
sdk_lib=$sdk/build/$sdk_target/libgizlet-sdk.a
if [ ! -f "$sdk_lib" ] ||
    [ -n "$(find "$sdk/include" "$sdk/src" -newer "$sdk_lib" -type f 2>/dev/null | head -1)" ]; then
    "$sdk/scripts/build.sh" "$sdk_target" >/dev/null
fi

cxx=${CXX:-${cross}g++}
cxxflags=${CXXFLAGS:-"-O2 -Wall -Wextra -Wpedantic -Werror"}
out=$root/build/$target
mkdir -p "$out"
version=$(python3 -c 'import sys,tomllib; print(tomllib.load(open(sys.argv[1],"rb"))["version"])' "$root/gizlet.toml")

device_input=$sdk/build/third_party/device-input/$triple/release/libgizlet_device_input.a
[ -f "$device_input" ] || {
    echo "build.sh: missing $device_input; run sdk/scripts/build.sh $sdk_target" >&2
    exit 1
}

app_libs="$sdk_lib $device_input"
link_flags="-lpthread -ldl -lm"
if [ "$target" = host ]; then
    raylib_dir=$sdk/third_party/raylib/host/lib
    link_flags="-L $raylib_dir -l:libraylib.so.600 -Wl,-rpath,$raylib_dir $link_flags"
else
    raylib_dir=$sdk/third_party/raylib/lib
    link_flags="-L $raylib_dir -l:libraylib.so.600 -Wl,--allow-shlib-undefined $link_flags"
    app_libs="$app_libs -static-libstdc++ -static-libgcc -Wl,-s"
fi
[ -f "$raylib_dir/libraylib.so.600" ] || {
    echo "build.sh: missing $raylib_dir/libraylib.so.600" >&2
    exit 1
}

# shellcheck disable=SC2086
"$cxx" -std=c++23 $cxxflags $define \
    -I "$root/src" \
    -I "$sdk/include" \
    -isystem "$sdk/third_party/raylib" \
    -DINSTALLER_VERSION="\"$version\"" \
    -ffunction-sections -fdata-sections \
    -Wl,--gc-sections,--as-needed \
    -o "$out/remote-ops-installer" \
    src/main.cpp src/install_protocol.cpp src/install_server.cpp src/self_test.cpp \
    $app_libs $link_flags

echo "$out/remote-ops-installer"
