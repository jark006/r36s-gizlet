#!/bin/sh
# 诊断捕获采用合成状态；不替代真实路线或商店capture.sh。
set -eu
cd "$(dirname "$0")/.."
if [ "${GIZLET_CAPTURE_SKIP_BUILD:-0}" != 1 ]; then
    ./scripts/build.sh host >/dev/null
fi
sdk=${GIZLET_SDK_DIR:-../../sdk}
cxx=${CXX:-g++}
"$cxx" -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror \
    -I src -I "$sdk/include" -isystem "$sdk/third_party/raylib" \
    tools/capture_ui.cpp src/scene.cpp src/bob_model.cpp src/model_geometry.cpp src/world_geometry.cpp src/game.cpp src/content.cpp src/production_content.cpp \
    "$sdk/build/host/libgizlet-sdk.a" \
    "$sdk/build/third_party/device-input/x86_64-unknown-linux-gnu/release/libgizlet_device_input.a" \
    -L "$sdk/third_party/raylib/host/lib" -l:libraylib.so.600 \
    -Wl,-rpath,"$(cd "$sdk/third_party/raylib/host/lib" && pwd)" \
    -lpthread -ldl -lm -o build/host/capture-ui
width=${1:-640}
height=${2:-480}
exec ./build/host/capture-ui "build/ui-$width-$height" "$width" "$height"
