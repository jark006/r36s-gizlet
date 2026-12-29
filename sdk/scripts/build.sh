#!/bin/sh
# scripts/build.sh [host|aarch64]
#
# 编译 Gizlet SDK 静态库到 build/<target>/libgizlet-sdk.a。
# host 使用本机 g++，aarch64 使用 aarch64-linux-gnu-g++ 并定义 GIZLET_DEVICE_BUILD。
# 首次构建会调用 cargo 编译 third_party/device-input 的 C ABI 静态库。
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

case ${1:-host} in
host)
    target=host
    triple=x86_64-unknown-linux-gnu
    cross=
    features=capi
    ;;
web|wasm32-unknown-emscripten)
    target=web
    triple=wasm32-unknown-emscripten
    cross=
    features=
    ;;
aarch64|aarch64-unknown-linux-gnu)
    target=aarch64
    triple=aarch64-unknown-linux-gnu
    cross=aarch64-linux-gnu-
    features=capi,evdev
    ;;
*)
    echo "usage: scripts/build.sh [host|aarch64|web]" >&2
    exit 2
    ;;
esac

if [ "$target" = web ]; then
    emsdk=${GIZLET_EMSDK_DIR:-/home/jark006/.cache/energy-island-tools/emsdk}
    cxx=${EMXX:-$emsdk/upstream/emscripten/em++}
    ar=${EMAR:-$emsdk/upstream/emscripten/emar}
    [ -x "$cxx" ] && [ -x "$ar" ] || {
        echo "build.sh: 缺少 Emscripten；设置 GIZLET_EMSDK_DIR 或 EMXX/EMAR" >&2
        exit 1
    }
else
    cxx=${CXX:-${cross}g++}
    ar=${AR:-${cross}ar}
fi
cxxflags=${CXXFLAGS:-"-O2 -Wall -Wextra -Wpedantic -Werror"}
out=$root/build/$target

[ -f "$root/third_party/raylib/raylib.h" ] || {
    echo "build.sh: missing third_party/raylib/raylib.h" >&2
    exit 1
}

device_input=$root/third_party/device-input
device_input_lib=$root/build/third_party/device-input/$triple/release/libgizlet_device_input.a
if [ "$target" != web ] && [ ! -f "$device_input_lib" ]; then
    command -v cargo >/dev/null 2>&1 || {
        echo "build.sh: missing cargo; install Rust or provide $device_input_lib" >&2
        exit 1
    }
    export CARGO_TARGET_DIR=$root/build/third_party/device-input
    if [ "$target" = aarch64 ]; then
        export CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER=aarch64-linux-gnu-gcc
    fi
    (cd "$device_input" && cargo rustc --release --locked --features "$features" \
        --crate-type staticlib --target "$triple")
fi

rm -rf "$out/obj"
mkdir -p "$out/obj"
defines=
if [ "$target" = aarch64 ]; then
    defines="-DGIZLET_DEVICE_BUILD=1"
fi

sources="
env
clock
input
save
display
render_target
gfx
font_store
menu
math3d
render3d
audio
game_loop
"
objects=
for name in $sources; do
    obj=$out/obj/$name.o
    # shellcheck disable=SC2086
    "$cxx" -std=c++23 $cxxflags $defines \
        -I "$root/include" \
        -isystem "$root/third_party/raylib" \
        -isystem "$root/third_party/device-input/rust/include" \
        -ffunction-sections -fdata-sections \
        -c "$root/src/$name.cpp" -o "$obj"
    objects="$objects $obj"
done

rm -f "$out/libgizlet-sdk.a"
# shellcheck disable=SC2086
"$ar" rcs "$out/libgizlet-sdk.a" $objects
echo "$out/libgizlet-sdk.a"
