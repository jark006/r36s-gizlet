#!/bin/sh
# Host unit tests, cross build, package and package verification.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

for script in scripts/*.sh; do
    sh -n "$script"
done

mkdir -p build
cc -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc \
    -o build/host-config-test tests/config_test.c src/config.c
./build/host-config-test

./scripts/package.sh
python3 scripts/verify.py
