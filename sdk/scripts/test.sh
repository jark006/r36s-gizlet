#!/bin/sh
# 运行主机单元测试与渲染测试（需要可用的图形显示），并验证 aarch64 交叉编译。
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

for script in scripts/*.sh; do
    sh -n "$script"
done

./scripts/build.sh host
./scripts/build.sh aarch64 >/dev/null

cxx=${CXX:-g++}
host_raylib="$root/third_party/raylib/host/lib"
host_device_input="$root/build/third_party/device-input/x86_64-unknown-linux-gnu/release/libgizlet_device_input.a"
cxxflags=${CXXFLAGS:-"-O2 -Wall -Wextra -Wpedantic -Werror"}
out="$root/build/test"
mkdir -p "$out/output"

compile_test() {
    name=$1
    # shellcheck disable=SC2086
    "$cxx" -std=c++23 $cxxflags \
        -I "$root/include" -I "$root/tests" \
        -isystem "$root/third_party/raylib" \
        -isystem "$root/third_party/device-input/rust/include" \
        "$root/tests/$name.cpp" "$root/build/host/libgizlet-sdk.a" \
        "$host_device_input" \
        -L "$host_raylib" -l:libraylib.so.600 \
        -Wl,-rpath,"$host_raylib" -lpthread -ldl -lm \
        -o "$out/$name"
}

compile_test core_test
compile_test render_test
"$out/core_test"
if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    "$out/render_test" "$out/output"
else
    echo "render_test skipped: no display (set DISPLAY or WAYLAND_DISPLAY to run it)"
fi

echo "sdk tests ok"
