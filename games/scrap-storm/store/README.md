# 商店美术与文案

- `icon.png`：512×512 全出血图标，由 `gen_icon.py` 生成（仅依赖 Python 标准库）：

  ```sh
  python3 store/gen_icon.py
  ```

  `gizlet.toml` 的 `icon` 字段指向本文件；`scripts/pack.py` 会把它打包到 `.gzl` 根目录的 `icon.png`，并在 `manifest.json` 中写入 `"icon": "icon.png"`。

- `cover.png`：1920×1080（16:9）全出血封面，由 `gen_cover.py` 使用 Pillow 绘制项目原创磁车、刀片与机器人元素：

  ```sh
  python3 store/gen_cover.py
  ```

- `screenshots/`：5 张 1024×768（4:3）实机截图，由 `capture_screenshots.sh` 使用当前桌面构建重拍：

  ```sh
  ./store/capture_screenshots.sh
  ```

  顺序为战斗核心画面（`01-battle.png`）、废场督公（`02-boss.png`）、磁车改装（`03-upgrade.png`）、下一轮敌群（`04-round.png`）和标题页（`05-title.png`）。

- `about.en.md` / `about.zh-CN.md`：商店页英文与简体中文长描述。
- `gizlet.toml` 已引用封面、截图、双语 `about` 与 `[[controls]]`；封面、截图、文案和按键说明仅用于 Store 页面，打包时只有 `icon.png` 随 `.gzl` 分发。
