#!/bin/sh
# 统一开发入口；公开发布由主 Agent 按 P12 执行。
set -eu
cd "$(dirname "$0")/.."
mode=${1:-}
[ $# -eq 0 ] || shift
case $mode in
build) exec ./scripts/build.sh host "$@" ;;
run)
    ./scripts/build.sh host >/dev/null
    exec ./build/host/energy-island "$@"
    ;;
web) exec ./scripts/build.sh web "$@" ;;
test)
    for script in scripts/*.sh; do sh -n "$script"; done
    ./scripts/build.sh host >/dev/null
    ./build/host/energy-island --self-test
    python3 scripts/test_models.py
    python3 scripts/test_model_geometry.py
    python3 scripts/test_character_geometry.py
    python3 scripts/test_support.py
    python3 scripts/test_dynamic_geometry.py
    python3 scripts/test_geometry_transactions.py
    python3 scripts/test_geometry_reuse.py
    python3 scripts/test_world_build.py
    python3 scripts/test_triangle_build.py
    python3 scripts/test_terrain_cache.py
    python3 scripts/test_world_access.py
    python3 scripts/test_navigation.py
    python3 scripts/test_navigation_budget.py
    python3 scripts/test_supply.py
    python3 scripts/test_placement_saves.py
    python3 scripts/test_world_geometry.py
    python3 scripts/test_geometry_contract.py
    python3 scripts/test_environment.py
    python3 scripts/test_slice.py
    python3 scripts/test_production.py
    python3 scripts/test_memory_models.py
    python3 scripts/test_motion.py
    python3 scripts/test_hud.py
    python3 scripts/test_camera.py
    python3 scripts/validate_assets.py
    ./scripts/package.sh
    python3 scripts/verify.py
    ;;
package) exec ./scripts/package.sh "$@" ;;
test-web)
    ./scripts/build.sh web >/dev/null
    python=${GIZLET_BROWSER_PYTHON:-/home/jark006/.cache/energy-island-tools/venv/bin/python}
    [ -x "$python" ] || { echo "缺少 Playwright venv；设置 GIZLET_BROWSER_PYTHON" >&2; exit 1; }
    "$python" scripts/test_web.py "$@"
    "$python" scripts/test_controls.py
    "$python" scripts/test_slice_web.py
    "$python" scripts/test_camera_web.py
    "$python" scripts/test_hosted_audio.py
    exec "$python" scripts/test_production_web.py
    ;;
*) echo "用法: scripts/dev.sh build|run|test|package|web|test-web" >&2; exit 2 ;;
esac
