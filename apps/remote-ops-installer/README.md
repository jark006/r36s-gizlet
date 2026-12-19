# RemoteOps 安装器（配套 App）

`io.github.jark006.remote-ops-installer` 是 [RemoteOps 服务](../../services/remote-ops/README.md) 的配套 `kind = "app"` 安装代理。它声明 Gizlet OS 的 `permissions = ["packages.manage"]`，在前台运行时监听 `127.0.0.1:18023`，接收远程提交的本地 `.gzl` 或 Gizlet Store 链接，并调用官方 host API / broker 完成安装。

## 为什么需要单独的 App

Gizlet OS（v0.21.1 至 v0.22.3）的安全模型不允许服务直接安装软件包：

- 服务的 `capabilities` 只允许 `CAP_NET_ADMIN`、`CAP_NET_BIND_SERVICE`、`CAP_NET_RAW` 三个内核网络能力；
- `permissions` 只能由 `kind = "app"` 声明，服务没有 `GIZLET_BROKER` 和 `GIZLET_HOST_SOCK`；
- 非 root 安装入口只有 App 可用的两条：`gizlet host pkg install <PATH> --json`（需要 `packages.manage`，安装 `/home` 或 TF2 卡上的 `.gzl`，仅游戏/应用）和 `gizlet store install LINK`（仅 Store 应用）；
- 两条路径都必须在掌机屏幕上按方向键序列确认；没有 `/dev/gizlet-osd` 的旧内核上，本地安装会直接失败（无法弹出确认条）。

所以 RemoteOps 保持为常驻服务，本 App 按需打开，承担唯一需要的 App 权限上下文。

## 使用方式

1. 安装 App 包（`gizlet install dist/io.github.jark006.remote-ops-installer-*.gzl`）。
2. 在启动器里选中本应用按 Y 打开详情，打开 **管理软件包**（`packages.manage`）权限。
3. 从启动器启动本应用并保持在前台；界面显示 `127.0.0.1:18023` 和“等待安装请求”。
4. 通过 RemoteOps 执行（服务包内的 `remote-ops-install` 为静态 aarch64 命令；RemoteOps 服务环境里有 `GIZLET_SERVICE_DIR`，也可写完整路径 `/data/device/packages/services/io.github.jark006.remote-ops/bin/remote-ops-install`）：

   ```sh
   "$GIZLET_SERVICE_DIR/bin/remote-ops-install" --status
   "$GIZLET_SERVICE_DIR/bin/remote-ops-install" /path/to/game.gzl
   "$GIZLET_SERVICE_DIR/bin/remote-ops-install" --store gizlet.io/<owner>/<slug> [--dev]
   ```

   - 本地 `.gzl` 必须对 RemoteOps 服务用户可读；可先用 RemoteOps 的 `upload_file` 上传到 `$GIZLET_STATE_DIR/`（服务状态目录）再执行。App 会流式写入 `/home/remote-ops-installer/upload-<pid>-<n>.gzl`，调用 `gizlet host pkg install remote-ops-installer/<file> --json`，请求结束后删除暂存文件。仅支持游戏/应用（`kind = "app"`），服务与 runtime 会被 OS 拒绝。
   - `--store` 通过 App 的 broker 执行 `gizlet store install <LINK> [--dev]`，确认后进入 Store 下载队列异步安装；只支持 Store 应用，不支持服务。
   - 每次请求都会在屏幕顶部出现确认条，按提示的方向键序列（每次随机）再按 A 完成安装；B 或 Home 取消。答错会让本 App 在本次开机内不能再请求安装，这是 Gizlet OS 的规则。
   - 命令成功时退出码 0，失败（权限未开、儿童模式、校验失败、用户取消等）退出码 1，并把服务端返回的 JSON 输出到标准输出；参数错误退出码 2。
   - 端口可用 `--port` 或 `REMOTE_OPS_INSTALLER_PORT` 修改，服务包内的 `remote-ops-install` 同样支持。
5. 安装完成后按 B 退出本应用。

## 本机 HTTP 接口

仅绑定 `127.0.0.1`，`curl` 也可直接调用（无需额外鉴权，安装仍受屏幕确认保护）：

| 请求 | 作用 |
| --- | --- |
| `PUT /install/<name>.gzl`，请求体为包内容，必须带 `Content-Length`（≤ 2 GiB） | 暂存并调用 `gizlet host pkg install ... --json` |
| `POST /store-install[?dev=1]`，请求体为 Store 链接 | 调用 `gizlet store install LINK [--dev]` |
| `GET /status` | 当前阶段（`idle` / `receiving` / `waiting_confirmation`）与最近请求记录 |
| `GET /` | 纯文本接口说明 |

错误返回 `{"ok":false,"action":...,"exit_code":N,"message":"..."}` 及相应 4xx/5xx 状态码；成功返回 `{"ok":true,...}` 与 200。请求按顺序逐个处理。

## 构建与测试

依赖主机工具链、SDK（默认 `../../sdk`，可用 `GIZLET_SDK_DIR` 覆盖）和 Python 3.11+：

```sh
./scripts/dev.sh build        # 编译桌面版本 build/host/remote-ops-installer
./scripts/dev.sh run          # 运行桌面版本（首次可加 --home /tmp/roi-home 避开 /home 权限）
./scripts/dev.sh test         # 协议自测 + 安装服务端主机测试 + 交叉编译 + 打包校验
./scripts/dev.sh package      # 仅生成 aarch64-unknown-linux-gnu / lite 的 dist/*.gzl
```

桌面运行与截图（环境变量由 SDK 提供）：

```sh
mkdir -p /tmp/roi-home
GIZLET_SDK_FRAMES=3 GIZLET_SDK_SCREENSHOT=/tmp/installer-ui.png \
GIZLET_LANG=zh-CN ./scripts/dev.sh run --port 18025 --home /tmp/roi-home
```

## 为什么没有 Web 包

本应用依赖 Gizlet OS 的设备侧历史接口：`GIZLET_BROKER` / `GIZLET_HOST_SOCK`、`packages.manage` 权限、`gizlet` CLI 和 `/dev/gizlet-osd` 屏幕确认条。这些在浏览器环境（`wasm32-unknown-emscripten`、`tier = "full"`）中都不存在，因此不提供 Web 包。

## 已知限制

- 必须由用户手动启动并保持前台；它不能替代 RemoteOps 服务的开机自启与常驻。
- 每次安装都要在掌机上确认，无法无人值守。
- 首次使用需在应用详情开启 `packages.manage`；儿童模式下不可用。
- Store 安装是加入下载队列后返回，实际下载/安装进度在 Store 与通知里查看。
- 本应用仅用于本地调试，不计划发布到 Gizlet Store，因此不提供商店图标、封面、截图、about/controls 与发布工作流（`check-project.py` 的 listing/ci 项属预期缺失）。

## 主机与真机验证记录（2026-12-18）

主机：

- `./scripts/dev.sh test` 通过：协议自测、`tests/server_test.cpp`（成功安装、暂存清理、失败透传、Store 链接、错误请求、状态接口）、aarch64 交叉编译、打包与包结构校验。
- 桌面 640×480 中英文截图确认标题、状态、使用说明、最近请求与底部提示排版清晰，无重叠溢出。
- 与 RemoteOps 服务包内 `remote-ops-install` 的 HTTP 请求/响应契约由 `services/remote-ops/tests/install_ctl_test.py` 覆盖，并做过真实 App + helper 的主机端到端联调。

真机（192.168.43.201，Gizlet OS v0.21.1，R36S/G80C，640×480）：

- 通过 root SSH `gizlet install` 安装更新后的 RemoteOps 服务包（含 `bin/remote-ops-install`）和本 App 包；服务 `running`，8022 正常监听，`gizlet list` 显示 `io.github.jark006.remote-ops-installer 0.1.0`。
- 以 root 直接写入当前 profile 的 `launcher/permissions.json` 授予 `packages.manage`（测试自动化；未验证在启动器应用详情中手动切换开关的界面操作）。
- `gizlet start io.github.jark006.remote-ops-installer` 交屏成功，应用以 UID 20010 运行并监听 `127.0.0.1:18023`。
- 把测试应用包放入服务状态目录后，以服务用户 UID 20002 运行 `remote-ops-install <path>`：App 调用 `gizlet host pkg install ... --json` 弹出真实屏幕确认条；通过 `/dev/uinput` 虚拟手柄应答随机方向键序列（自动化遍历 64 种序列，第 28 次命中 `d l r A`），成功安装 `io.example.remote-ops-test 0.1.0`，`/home/remote-ops-installer/` 暂存文件已清理。答错序列时返回 `permission_denied` 锁定 JSON，与 OS 规则一致。
- 通过 RemoteOps MCP（服务用户 UID 20002）调用 `remote-ops-install --status` 成功拿到 App 状态与最近记录；`remote-ops-install --store definitely-not-a-valid-link` 返回 `gizlet: ... leads nowhere` 的失败 JSON，退出码 1。
- 向运行中的应用发送虚拟手柄 B 键后进程退出、18023 端口关闭，启动器重新启动并恢复屏幕。
- 测试结束后卸载 `io.example.remote-ops-test` 并清理 `/tmp`、临时暂存文件与确认锁定目录；保留本 App 安装和测试用权限授予。

未覆盖：在启动器界面中手动开关权限、实体按键应答确认条、真实 Store 链接的确认与下载队列、儿童模式、真机界面截图（界面排版仅在主机 640×480 截图验证）。

## 真机复验（2026-12-20，Gizlet OS v0.27.0）

- `gizlet start io.github.jark006.remote-ops-installer` 交屏后应用以 UID 20010 运行并监听 `127.0.0.1:18023`；RemoteOps MCP（服务用户 UID 20002）调用 `remote-ops-install --status` 返回空闲状态。
- 把 `apps/sdk-demo` 的构建包 `io.github.jark006.gizlet-sdk-demo-0.1.0-aarch64-unknown-linux-gnu-lite.gzl` 放入服务状态目录后，以服务用户 UID 20002 通过 RemoteOps `exec` 执行 `remote-ops-install ./sdk-demo.gzl`：App 调用 `gizlet host pkg install ... --json` 弹出真实硬件 OSD 确认条（请求方“RemoteOps 安装器”、目标“Gizlet SDK 示例”、`v0.1.0 · 661 KB` 与随机方向序列），经 `/dev/uinput` 虚拟手柄应答 `↑ ↓ ↓ A` 后返回 `{"ok":true,"action":"install-local","exit_code":0,"message":"{\"id\":\"io.github.jark006.gizlet-sdk-demo\",\"version\":\"0.1.0\"}"}`；`gizlet list` 显示 `io.github.jark006.gizlet-sdk-demo 0.1.0`，`/home/remote-ops-installer/` 暂存文件已清理。
- 640×480 真机截图确认主界面显示正常，最近请求列表同时列出本次成功记录。
- 验证答错确认序列时 OS 返回 `permission_denied` 并在 `/run/gizlet/confirm-locked/` 写入锁定，重启后清除，与 OS 规则一致。
- 测试结束后卸载 `io.github.jark006.gizlet-sdk-demo`，清理服务状态目录内的临时工具/上传包及确认锁定目录。
- 连贯自动化回归：同一脚本通过 RemoteOps MCP stdio（`upload_file` 传输安装包、`process_start` 以服务用户发起安装）串联 root SSH 启动安装器、读取硬件 OSD 自动识别序列 `← → →` 并经虚拟手柄应答 A、校验安装结果与暂存清理后发送 B 自动退出；安装器进程退出、18023 端口关闭，启动器恢复。首次运行因识别脚本未按字形 bbox 裁剪 y 区间把 `↑` 判成 `↓` 触发 OS `permission_denied` 锁定，修正后清除测试机锁文件重跑通过。
- 确认条读取、序列自动识别、虚拟手柄应答与 root SSH 配合经验已整理到 [docs/device-testing.md](../../docs/device-testing.md)。
