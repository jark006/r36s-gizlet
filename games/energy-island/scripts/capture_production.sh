#!/bin/sh
# P08正式制作的真实渲染检查；使用合成状态，输出不是商店截图。
set -eu
cd "$(dirname "$0")/.."
if [ "${GIZLET_CAPTURE_SKIP_BUILD:-0}" != 1 ]; then
    ./scripts/build.sh host >/dev/null
fi
sdk=${GIZLET_SDK_DIR:-../../sdk}
cxx=${CXX:-g++}
"$cxx" -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror \
    -I src -I "$sdk/include" -isystem "$sdk/third_party/raylib" \
    tools/capture_production.cpp src/scene.cpp src/bob_model.cpp src/model_geometry.cpp \
    src/world_geometry.cpp src/game.cpp src/content.cpp src/production_content.cpp \
    "$sdk/build/host/libgizlet-sdk.a" \
    "$sdk/build/third_party/device-input/x86_64-unknown-linux-gnu/release/libgizlet_device_input.a" \
    -L "$sdk/third_party/raylib/host/lib" -l:libraylib.so.600 \
    -Wl,-rpath,"$(cd "$sdk/third_party/raylib/host/lib" && pwd)" \
    -lpthread -ldl -lm -o build/host/capture-production
width=${1:-640}
height=${2:-480}
exec ./build/host/capture-production "build/p08-ui-$width-$height" "$width" "$height"
