# 废铁磁暴协作指南

请先阅读 [README.md](README.md) 与 [sdk/README.md](../../sdk/README.md)。本项目是 Gizlet OS 的 `kind = "app"` 游戏（`io.github.jark006.scrap-storm`），由旧工作区 `r36s-workspace/games/scrap-storm` 移植而来。

## 命令

- `./scripts/dev.sh build`：编译桌面版本到 `build/host/scrap-storm`。
- `./scripts/dev.sh run [ARGS...]`：编译并运行桌面版本。
- `./scripts/dev.sh test`：运行 `--self-test`、交叉编译、打包并校验 `dist/*.gzl`。
- `./scripts/dev.sh package`：生成 `aarch64-unknown-linux-gnu` / `lite` 的 `.gzl`。
- `python3 tools/gen_assets.py`：重新生成原创循环背景音乐 `assets/music.wav`、督公音乐 `assets/boss.wav` 与全部 `assets/sfx_*.wav` 音效。
- `python3 store/gen_icon.py`：重新生成 512×512 全出血图标 `store/icon.png`。

## 规则

- 复用本工作区 `sdk/`（raylib 6、官方 `device-input`、Gizlet Sans、`GameMenu`、`Gfx`、`Audio`、`Save`、`GameLoop`），不要在项目中另写输入映射、字体图集或旧 `r36s-workspace/runtime` 代码。
- 逻辑（`game.*`）与渲染（`scene.*`）分离，核心玩法可用 `--self-test` 在无窗口环境验证；保持 `-Wall -Wextra -Wpedantic -Werror`。
- 打包脚本生成的 manifest 为 schema 1 应用，字段需与 `gizlet.toml`、`scripts/verify.py` 同步；版本号只来自 `gizlet.toml`，并由 `scripts/build.sh` 以 `SCRAP_STORM_VERSION` 宏编入程序。
- 真机由非 root 用户运行，包目录只读，状态写入 `$GIZLET_SAVE_DIR`（高分存档 `scrap-storm.sav`、音量设置 `scrap-storm.cfg`）；不要在退出路径调用 raylib 的 `CloseWindow`（由 SDK 在设备构建中跳过）。
- 新增行为时补充 `--self-test` 用例；除非用户明确要求，否则不要提交或推送。
