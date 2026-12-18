# 素材来源与许可

## 游戏内素材

- 战场、磁车、机器人、弹幕、拾取物与界面：由 `src/scene.cpp` 代码绘制，原创，随项目 MIT 许可发布。
- `assets/music.wav`、`assets/boss.wav`、`assets/sfx_*.wav`：由 `tools/gen_assets.py` 合成，原创，随项目 MIT 许可发布。
- `store/icon.png`：由 `store/gen_icon.py` 生成，原创，随项目 MIT 许可发布。
- `store/cover.png`：由 `store/gen_cover.py` 生成，原创，随项目 MIT 许可发布。
- `store/screenshots/*.png`：由 `store/capture_screenshots.sh` 从当前版本真实渲染并截取，随项目 MIT 许可发布。
- 封面生成脚本使用系统 Noto Sans CJK 与 DejaVu Sans Mono 字体渲染静态文字；游戏运行时使用 Gizlet SDK 提供的 Gizlet Sans。

## 第三方依赖

- raylib 6：Copyright (c) 2013-2026 Ramon Santamaria (@raysan5)，zlib/libpng 风格许可，见 `packaging/licenses/raylib-LICENSE.txt`。
- gizlet/device-input：Copyright (c) 2026 gizlet，MIT，见 `packaging/licenses/device-input-LICENSE.txt`。
- Gizlet SDK：本工作区 `sdk/`，MIT，见仓库 `LICENSE`。
