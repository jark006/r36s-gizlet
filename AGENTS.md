# 仓库协作指南

## 职责

开发者负责提出产品目标、游戏创意、方向与体验反馈。Agent 对实现承担端到端责任，包括架构、工具链、素材、调试、打包、真机验证与文档。自行决定可逆的工程细节，说明会影响行为的假设，只汇报已经验证的结果。默认使用简体中文沟通；本工作区的文档、代码注释、提交说明和用户说明均使用中文，专有名词、命令、路径与标识符除外。开始工作前先阅读 `README.md`、`docs/gizlet.md` 以及目标项目的 `AGENTS.md`。

## 项目结构与模块组织

后续项目应各自独立，共享基础组件集中在 `sdk/`：

- `sdk/`：C++23 + raylib 6 + 官方 `device-input` 的共享基础组件（输入、2D/3D、字体、菜单、音频、存档、主循环），供应用和游戏静态链接。
- `services/<name>/`：后台服务（当前为 `remote-ops`）。
- `apps/<name>/`：独立应用（当前有基于 SDK 的示例模板 `sdk-demo`）。
- `games/<name>/`：游戏。
- `docs/`：共享的 Gizlet 参考资料与流程说明。

每个项目自行管理源码、测试、脚本、素材、`gizlet.toml`、文档及项目级 `AGENTS.md`。新增项目时同步更新根目录 `README.md`。新应用或游戏可从复制 `apps/sdk-demo/` 开始。

## 构建、测试与开发命令

在目标项目目录中执行命令。共享 SDK、示例与 `remote-ops` 依赖 `aarch64-linux-gnu-g++` 和 Python 3.11+：

- `sdk/scripts/test.sh`：SDK 主机单元/渲染测试与 aarch64 交叉编译；`sdk/scripts/build.sh host|aarch64` 只构建静态库。
- `apps/sdk-demo/scripts/dev.sh {build|run|test|package}`：示例应用的桌面构建/运行、自测打包装校验与打包。
- 以下为 `services/remote-ops/` 的命令：

- `./scripts/dev.sh test`：运行主机测试、Shell 语法检查、交叉编译、打包并校验包结构。
- `./scripts/dev.sh build`：编译到 `build/bin/`。
- `./scripts/dev.sh package`：生成 `aarch64-unknown-linux-gnu` / `lite` 的 `dist/*.gzl`。
- `./scripts/dev.sh run`：按设计会失败，因为服务没有屏幕；安装 `.gzl` 后使用 `gizlet start io.github.jark006.remote-ops`。

## 代码风格与命名约定

- C++ 代码使用 C++23、4 空格缩进、大括号另起一行；类型使用 `PascalCase`，函数和变量使用 `snake_case`，常量使用 `k` 前缀；SDK 公共代码位于 `gizlet` 命名空间，服务内部代码位于 `remote_ops` 命名空间；保持 `-Wall -Wextra -Wpedantic -Werror`。
- 脚本使用 POSIX `sh` 和 `set -eu`；Python 使用 3.11+ 标准库及 `snake_case`。
- 保持 `gizlet.toml`、打包脚本与校验脚本同步；包装上游项目时，版本号与上游发布保持一致。

## 测试指南

每个项目保留可直接运行的测试。`sdk/tests/` 包含纯逻辑与真实 raylib 渲染测试（`render_test` 需要显示环境，无显示时由测试脚本跳过）；`sdk-demo` 提供 `--self-test` 与 `dev.sh test`；`remote-ops` 的 C++ 测试位于 `tests/`，按 `<area>_test.cpp` 命名（如 `config_test.cpp`），`./scripts/dev.sh test` 会编译测试并校验 manifest、权限、ELF 格式和 `CHECKSUMS`。新增行为应补充测试，当前未设置覆盖率门槛。UI、输入、音频、存档及服务生命周期变更应在真机上验证；不要把主机测试当作真机验证。

## 提交与 Pull Request 指南

提交主题使用简洁中文，例如 `对齐 RemoteOps 2.0.1 版本并添加使用说明页`，并保持每次提交聚焦。PR 说明应涵盖改动内容、验证命令、真机结果、关联 issue，以及涉及 UI 时的截图。

## 真机与本机环境

优先通过 `192.168.43.201:8022` 的 RemoteOps 进行真机测试（首次使用先调用 `remote-ops.set_remote`），先做只读检查。服务以非 root 身份运行：状态存放在 `$GIZLET_STATE_DIR`，包目录视为只读，避免加入需要 root 权限的操作。RemoteOps 服务用户没有 DRM/Launcher 权限：可直接运行无窗口的自测/探针，应用画面与物理按键需通过 Launcher 安装运行后在真机验证。需要 root 或 Launcher 权限时，可用 `ssh root@192.168.43.201`（密码 `0`）登录掌机执行 `gizlet install/start/run` 等操作；该设备仅作不重要的玩具测试机，没有数据安全需求。在 WSL ext4 中工作，额外 Python 依赖使用 `uv venv`；需要提权时交给开发者执行；访问 Windows 前先阅读 `~/.codex/windows-wsl.md`。
