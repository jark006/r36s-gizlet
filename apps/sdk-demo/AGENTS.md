# SDK 示例应用协作指南

请先阅读 [README.md](README.md) 与 [sdk/README.md](../../sdk/README.md)。本项目是 Gizlet OS 的 `kind = "app"` 示例，同时作为新应用/游戏的起点模板。

## 命令

- `./scripts/dev.sh build`：编译桌面版本到 `build/host/sdk-demo`。
- `./scripts/dev.sh run [ARGS...]`：编译并运行桌面版本。
- `./scripts/dev.sh test`：运行 `--self-test`、交叉编译、打包并校验 `dist/*.gzl`。
- `./scripts/dev.sh package`：生成 `aarch64-unknown-linux-gnu` / `lite` 的 `.gzl`。

## 规则

- 逻辑（`game.*`）与渲染（`scene.*`）分离，核心玩法可用 `--self-test` 在无窗口环境验证；保持 `-Wall -Wextra -Wpedantic -Werror`。
- 使用 SDK 的 `Gfx`、`GameLoop`、`GameMenu`、`InputDevice`、`Save`、`Render3d`、`Audio` 组件，不要在项目中另写输入映射或字体图集。
- 打包脚本生成的 manifest 为 schema 1 应用，字段需与 `gizlet.toml`、`scripts/verify.py` 同步；版本号只来自 `gizlet.toml`。
- 真机由非 root 用户运行，包目录只读，状态写入 `$GIZLET_SAVE_DIR`；不要在退出路径调用 raylib 的 `CloseWindow`（由 SDK 在设备构建中跳过）。
- 除非用户明确要求，否则不要提交或推送。
