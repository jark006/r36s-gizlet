# RemoteOps 安装器协作规则

请先阅读 [README.md](README.md)。本项目是 Gizlet OS 的 `kind = "app"` 配套安装器（`io.github.jark006.remote-ops-installer`），为 [RemoteOps 服务](../../services/remote-ops/README.md) 提供官方允许的安装入口。

## 命令

- `./scripts/dev.sh build`：编译桌面版本到 `build/host/remote-ops-installer`。
- `./scripts/dev.sh run [ARGS...]`：编译并运行桌面版本（可加 `--home /tmp/roi-home`）。
- `./scripts/dev.sh test`：协议自测、安装服务端主机测试、交叉编译、打包并校验 `.gzl`。
- `./scripts/dev.sh package`：生成 `aarch64-unknown-linux-gnu` / `lite` 的 `.gzl`。

## 规则

- 只能声明 `permissions = ["packages.manage"]`；services 不能声明 permissions，也不要试图让本应用绕过屏幕确认。
- 监听地址固定为 `127.0.0.1`，默认端口 18023；不要绑定外网地址。请求串行处理。
- 本地 `.gzl` 只能通过 `/home` 暂存并调用 `gizlet host pkg install`；服务与 runtime 会被 OS 拒绝，不要另写安装逻辑。
- 暂存目录内的文件在请求结束（成功或失败）后删除，启动时清理遗留 `upload-*.gzl`。
- 使用 SDK 的 `Gfx`/`Display`/`GameLoop` 和字体；不要在退出路径调用 `CloseWindow`（SDK 设备构建已处理）。
- `gizlet.toml`、`scripts/pack.py` 生成的 manifest 与 `scripts/verify.py` 保持同步；版本号只来自 `gizlet.toml`。
- 使用 `-Wall -Wextra -Wpedantic -Werror`。主机测试不能冒充真机验证。
- 本项目与 RemoteOps 服务目前仅用于本地调试，不计划发布到 Gizlet Store；除非需求变更，不要补充商店图标、封面、截图、about、controls、`hosted` 字段或发布工作流。
- 除非用户明确要求，不要提交或推送。
