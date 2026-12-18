#!/bin/sh
# 生成商店截图 store/screenshots/*.png（1024×768，同一简体中文界面）。
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

./scripts/build.sh host >/dev/null

out=$root/store/screenshots
mkdir -p "$out"

capture()
{
    state=$1
    output=$2
    GIZLET_LANG=zh-CN \
    GIZLET_SDK_WINDOW=1024x768 \
    GIZLET_SDK_DEBUG_STATE="$state" \
    GIZLET_SDK_FRAMES=90 \
    GIZLET_SDK_FIXED_DELTA_MS=1 \
    GIZLET_SDK_AUDIO=0 \
    GIZLET_SDK_SCREENSHOT="$out/$output" \
        "$root/build/host/scrap-storm" >/dev/null
}

capture supply 01-battle.png
capture boss 02-boss.png
capture upgrade 03-upgrade.png
capture round 04-round.png
capture title 05-title.png
