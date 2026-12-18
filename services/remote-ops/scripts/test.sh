#!/bin/sh
# 主机单元测试、交叉编译、打包并校验包结构。
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

for script in scripts/*.sh; do
    sh -n "$script"
done

mkdir -p build
cxx=${CXX:-g++}
"$cxx" -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc \
    -o build/host-config-test tests/config_test.cpp src/config.cpp
./build/host-config-test
"$cxx" -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc \
    -o build/host-script-test tests/script_test.cpp src/script.cpp
./build/host-script-test
"$cxx" -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc \
    -o build/host-install-ctl src/install_ctl.cpp
python3 tests/install_ctl_test.py ./build/host-install-ctl

./scripts/package.sh
python3 scripts/verify.py
