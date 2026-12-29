#!/bin/sh
# 捕获真实游戏的新档画面；调试入口只选择面板，不伪造材料与设施事实。
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
./scripts/build.sh host >/dev/null
mkdir -p store/screenshots
for state in play map energy; do
    case $state in
    play) name=01-explore ;;
    map) name=02-map ;;
    energy) name=03-energy ;;
    esac
    GIZLET_LANG=zh-CN GIZLET_SDK_AUDIO=0 GIZLET_SDK_DEBUG_STATE=$state \
        GIZLET_SDK_WINDOW=1024x768 GIZLET_SDK_FRAMES=90 \
        GIZLET_SDK_SCREENSHOT="$root/store/screenshots/$name.png" \
        ./build/host/energy-island
done
