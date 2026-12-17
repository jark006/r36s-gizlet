# 仓库协作指南

## 职责

开发者负责提出产品目标、游戏创意、方向与体验反馈。Agent 对实现承担端到端责任，包括架构、工具链、素材、调试、打包、真机验证与文档。自行决定可逆的工程细节，说明会影响行为的假设，只汇报已经验证的结果。默认使用简体中文沟通；本工作区的文档、代码注释、提交说明和用户说明均使用中文，专有名词、命令、路径与标识符除外。开始工作前先阅读 `README.md`、`docs/gizlet.md` 以及目标项目的 `AGENTS.md`。

## 项目结构与模块组织

本工作区仍在起步阶段，目前唯一的项目是 `services/remote-ops/`。后续项目应各自独立：

- `services/<name>/`：后台服务（当前为 `remote-ops`）。
- `apps/<name>/`：独立应用。
- `games/<name>/`：游戏。
- `docs/`：共享的 Gizlet 参考资料与流程说明。

每个项目自行管理源码、测试、脚本、素材、`gizlet.toml`、文档及项目级 `AGENTS.md`。新增项目时同步更新根目录 `README.md`。

## 构建、测试与开发命令

在目标项目目录中执行命令。`services/remote-ops/` 依赖 `aarch64-linux-gnu-g++` 和 Python 3.11+：

- `./scripts/dev.sh test`：运行主机测试、Shell 语法检查、交叉编译、打包并校验包结构。
- `./scripts/dev.sh build`：编译到 `build/bin/`。
- `./scripts/dev.sh package`：生成 `aarch64-unknown-linux-gnu` / `lite` 的 `dist/*.gzl`。
- `./scripts/dev.sh run`：按设计会失败，因为服务没有屏幕；安装 `.gzl` 后使用 `gizlet start io.github.jark006.remote-ops`。

## 代码风格与命名约定

- C++ 代码使用 C++23、4 空格缩进、大括号另起一行；类型使用 `PascalCase`，函数和变量使用 `snake_case`，常量使用 `k` 前缀，服务内部代码位于 `remote_ops` 命名空间；保持 `-Wall -Wextra -Wpedantic -Werror`。
- 脚本使用 POSIX `sh` 和 `set -eu`；Python 使用 3.11+ 标准库及 `snake_case`。
- 保持 `gizlet.toml`、打包脚本与校验脚本同步；包装上游项目时，版本号与上游发布保持一致。

## 测试指南

每个项目保留可直接运行的测试。`remote-ops` 的 C++ 测试位于 `tests/`，按 `<area>_test.cpp` 命名（如 `config_test.cpp`）；`./scripts/dev.sh test` 会编译测试并校验 manifest、权限、ELF 格式和 `CHECKSUMS`。新增行为应补充测试，当前未设置覆盖率门槛。UI、输入、音频、存档及服务生命周期变更应在真机上验证；不要把主机测试当作真机验证。

## 提交与 Pull Request 指南

提交主题使用简洁中文，例如 `对齐 RemoteOps 2.0.1 版本并添加使用说明页`，并保持每次提交聚焦。PR 说明应涵盖改动内容、验证命令、真机结果、关联 issue，以及涉及 UI 时的截图。

## 真机与本机环境

优先通过 `192.168.43.201:8022` 的 RemoteOps 进行真机测试，先做只读检查。服务以非 root 身份运行：状态存放在 `$GIZLET_STATE_DIR`，包目录视为只读，避免加入需要 root 权限的操作。在 WSL ext4 中工作，额外 Python 依赖使用 `uv venv`；需要提权时交给开发者执行；访问 Windows 前先阅读 `~/.codex/windows-wsl.md`。
