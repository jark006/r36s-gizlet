# RemoteOps Gizlet 服务协作规则

请先阅读 [README.md](README.md)。本仓库的 `services/remote-ops/` 是 Gizlet OS 的 `kind = "service"` 项目（`io.github.jark006.remote-ops`）。

## 命令

- `./scripts/dev.sh test`：运行主机配置、脚本与 `remote-ops-install` 辅助命令测试，交叉编译、打包并校验包结构。
- `./scripts/dev.sh package`：为 `aarch64-unknown-linux-gnu` / `lite` 构建 `dist/*.gzl`。
- `./scripts/dev.sh build`：交叉编译到 `build/bin/`。
- `./scripts/dev.sh run`：按设计会失败；服务没有屏幕。

## 规则

- 技术栈：服务入口、配置、输入、脚本与设置程序全部使用 C++23；设置程序链接 Gizlet Runtime 1 的 raylib，并静态链接 C++ 运行库；服务入口为静态 C++23 二进制；上游 RemoteOps Agent 二进制位于 `vendor/`。
- 保持严格的编译器选项（`-Wall -Wextra -Wpedantic -Werror`）。
- 保持 `gizlet.toml`、`scripts/pack.py` 生成的 manifest 与 `scripts/verify.py` 同步。`gizlet.toml` 的 `version` 要与上游 RemoteOps 版本保持一致（当前为 `2.1.0`）；`scripts/build.sh` 会将其作为 `RO_VERSION` 传给设置程序。
- 所有服务状态存放在 `$GIZLET_STATE_DIR` 下；`$GIZLET_SERVICE_DIR` 视为只读。
- 服务以专用非 root UID 运行，不具备 capabilities，也没有 `GIZLET_BROKER`；不要加入需要 root 权限的操作。服务不能声明 `permissions`，软件包安装只能通过配套 App `io.github.jark006.remote-ops-installer`（`apps/remote-ops-installer/`）完成。
- 设置程序截图使用 `LoadImageFromScreen` + `ExportImage` 并传入绝对路径（`TakeScreenshot` 会把文件写到只读包目录）。不要重新加入 raylib 的 `CloseWindow`：Runtime 1 的 raylib 6.0 在 DRM 清理阶段会触发 SIGBUS（退出码 135）；从 `main` 返回可由进程退出释放 DRM master。
- 除非用户明确要求，否则不要提交或推送。
- RemoteOps 服务与配套安装器 App 目前仅用于本地调试，不计划发布到 Gizlet Store；除非需求变更，不要补充商店图标、封面、截图、about、controls、`hosted` 字段或发布工作流。
