#!/bin/sh
# 构建主机、Gizlet 或 Web；所有工具位置均可覆盖。
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
mode=${1:-host}
sdk=${GIZLET_SDK_DIR:-$root/../../sdk}
python=${PYTHON:-python3}
[ -f "$sdk/include/gizlet/gizlet.hpp" ] || { echo "缺少 SDK: $sdk" >&2; exit 1; }
version=$("$python" -c 'import sys,tomllib; print(tomllib.load(open(sys.argv[1],"rb"))["version"])' gizlet.toml)

case $mode in
host)
    target=host
    cxx=${CXX:-g++}
    triple=x86_64-unknown-linux-gnu
    define=
    ;;
aarch64|aarch64-unknown-linux-gnu)
    target=aarch64
    cxx=${CXX:-aarch64-linux-gnu-g++}
    triple=aarch64-unknown-linux-gnu
    define=-DGIZLET_DEVICE_BUILD=1
    ;;
web|wasm32-unknown-emscripten)
    target=web
    emsdk=${GIZLET_EMSDK_DIR:-/home/jark006/.cache/energy-island-tools/emsdk}
    cxx=${EMXX:-$emsdk/upstream/emscripten/em++}
    triple=wasm32-unknown-emscripten
    define=
    ;;
*) echo "用法: scripts/build.sh host|aarch64|web" >&2; exit 2 ;;
esac
command -v "$cxx" >/dev/null 2>&1 || { echo "缺少编译器: $cxx" >&2; exit 1; }
lib=$sdk/build/$target/libgizlet-sdk.a
if "$python" -c 'import pathlib,sys; root=pathlib.Path(sys.argv[1]); lib=pathlib.Path(sys.argv[2]); sys.exit(0 if not lib.exists() or any(p.stat().st_mtime>lib.stat().st_mtime for d in ("src","include","scripts") for p in (root/d).rglob("*") if p.is_file()) else 1)' "$sdk" "$lib"; then
    "$sdk/scripts/build.sh" "$target" >/dev/null
fi
./scripts/assets.sh >/dev/null
mkdir -p "build/$target"
flags=${CXXFLAGS:-"-O2 -Wall -Wextra -Wpedantic -Werror"}
if [ "$target" = web ]; then
    raylib=${GIZLET_WEB_RAYLIB:-/home/jark006/.cache/energy-island-tools/raylib-web/libraylib.web.a}
    [ -f "$raylib" ] || { echo "缺少 raylib 6 Web 库；设置 GIZLET_WEB_RAYLIB，构建方法见平台研究文档" >&2; exit 1; }
    mkdir -p dist/web
    # 所有美术与声音为本项目本地资产，随 wasm 内嵌，不产生跨站加载。
    # shellcheck disable=SC2086
    "$cxx" -std=c++23 $flags -I src -I "$sdk/include" -isystem "$sdk/third_party/raylib" \
        -DENERGY_ISLAND_VERSION="\"$version\"" \
        src/main.cpp src/game.cpp src/content.cpp src/production_content.cpp src/scene.cpp src/bob_model.cpp src/model_geometry.cpp src/world_geometry.cpp src/self_test.cpp src/platform_web.cpp \
        "$lib" "$raylib" -sUSE_GLFW=3 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 \
        -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=33554432 -sEXIT_RUNTIME=0 \
        -sEXPORTED_RUNTIME_METHODS=UTF8ToString,ccall,cwrap -sASSERTIONS=1 \
        --embed-file assets@assets -o dist/web/game.js
    cp web/index.html web/bootstrap.js web/style.css dist/web/
    rm -rf dist/web/licenses
    cp -R packaging/licenses dist/web/licenses
    printf '%s\n' "$root/dist/web/index.html"
else
    device_input=$sdk/build/third_party/device-input/$triple/release/libgizlet_device_input.a
    [ -f "$device_input" ] || { echo "缺少官方 device-input 库: $device_input" >&2; exit 1; }
    if [ "$target" = host ]; then
        raylib_dir=$sdk/third_party/raylib/host/lib
        link="-L $raylib_dir -l:libraylib.so.600 -Wl,-rpath,$raylib_dir -lpthread -ldl -lm"
    else
        raylib_dir=$sdk/third_party/raylib/lib
        link="-L $raylib_dir -l:libraylib.so.600 -Wl,--allow-shlib-undefined -static-libstdc++ -static-libgcc -Wl,-s -lpthread -ldl -lm"
    fi
    # shellcheck disable=SC2086
    "$cxx" -std=c++23 $flags $define -I src -I "$sdk/include" -isystem "$sdk/third_party/raylib" \
        -DENERGY_ISLAND_VERSION="\"$version\"" -ffunction-sections -fdata-sections \
        -Wl,--gc-sections,--as-needed -o "build/$target/energy-island" \
        src/main.cpp src/game.cpp src/content.cpp src/production_content.cpp src/scene.cpp src/bob_model.cpp src/model_geometry.cpp src/world_geometry.cpp src/self_test.cpp \
        "$lib" "$device_input" $link
    printf '%s\n' "$root/build/$target/energy-island"
fi
