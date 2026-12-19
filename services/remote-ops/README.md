# RemoteOps Agent（Gizlet 服务）

把 RemoteOps Agent 打包为 Gizlet OS 后台服务（`kind = "service"`，ID `io.github.jark006.remote-ops`）。安装后由 systemd 管理，开机自动启动，替代手工上传并在 `/tmp` 运行的临时 agent。

- 版本号与 RemoteOps 项目对齐（当前 `2.1.0`，见 `gizlet.toml`），由 `scripts/build.sh` 以 `RO_VERSION` 宏编入设置程序，在界面标题与使用说明页显示
- 内置“使用说明”页面：引导用户在电脑上从 <https://github.com/jark006/RemoteOps> 下载对应架构的 RemoteOps Proxy，并给出在 AI 客户端配置 stdio MCP 服务的 `command` / `args` 示例、`--remote` 可选与 `set_remote` 提示及自定义 PSK 说明
- 源码全部使用 C++23 编写，按配置、输入、脚本、服务控制与设置界面拆分模块
- 包内入口：`bin/remote-ops-service`（静态 aarch64，读取配置后 `exec` 包内 `bin/remote-ops-agent`）
- 包内辅助命令：`bin/remote-ops-install`（静态 aarch64），把本地 `.gzl` 或 Store 链接转交给配套 App `io.github.jark006.remote-ops-installer`，经掌机屏幕确认后完成安装
- 设置程序：`bin/remote-ops-settings`（动态链接 Runtime 1 的 `libraylib.so.600`，静态链接 C++ 运行库，640×480 全屏界面）
- 运行时目录：`/opt/gizlet/services/io.github.jark006.remote-ops/`（系统布局，由 Gizlet OS 决定）
- 配置文件：`$GIZLET_STATE_DIR/config`（root 侧为 `/run/gizlet/profile/services/io.github.jark006.remote-ops/config`，持久化在 profile 状态目录）

## 构建与打包

依赖：交叉编译器 `aarch64-linux-gnu-g++`（Ubuntu 包 `g++-aarch64-linux-gnu`）、Python 3.11+。

```sh
./scripts/dev.sh test      # 主机配置/脚本/install 辅助命令测试、交叉编译、打包 dist/*.gzl 并校验包结构
./scripts/dev.sh package   # 生成 dist/io.github.jark006.remote-ops-2.1.0-aarch64-unknown-linux-gnu-lite.gzl
./scripts/dev.sh build     # 只编译 build/bin/ 下的二进制
```

`./scripts/dev.sh test` 还会用 `tests/install_ctl_test.py` 针对本机假安装器服务验证 `remote-ops-install` 的 HTTP 请求、响应和错误退出码。

`./scripts/dev.sh run` 会报错退出：服务本身没有屏幕，需安装到掌机后从 Services 页面或 `gizlet start` 打开设置程序。

## 安装到掌机

```sh
# 在掌机（ssh root@192.168.43.201）上：
gizlet install /tmp/io.github.jark006.remote-ops-2.1.0-aarch64-unknown-linux-gnu-lite.gzl

gizlet service list
gizlet service status io.github.jark006.remote-ops
gizlet service logs io.github.jark006.remote-ops
ss -lntp | grep 8022
```

安装会立即启动服务，并把当前 profile 设为开机启动。更新同一 `.gzl` 会保留状态目录和开机设置。

打开设置界面（设备端/SSH）：

```sh
gizlet start io.github.jark006.remote-ops
# 或前台运行：gizlet run io.github.jark006.remote-ops
```

启动器 Services 页面中选择本服务也有 **Open settings**。

## 设置程序操作

- 方向键：移动选择；A（东键，遵循 `GIZLET_SWAP_AB`）：确认/输入；B（南键）：返回/取消；FN：由系统返回启动器
- **启动/停止服务**：调用 `gizlet service start|stop`，保存后立刻刷新状态
- **重启服务**：调用 `gizlet service restart`
- **监听端口**：数字键盘编辑，范围 1024–65535（默认 8022，主机固定 `0.0.0.0`）
- **连接密钥（PSK）**：屏幕键盘输入自定义密钥；留空保存即恢复使用 RemoteOps 内置默认 PSK
- **使用说明**：显示 RemoteOps Proxy 的仓库链接 <https://github.com/jark006/RemoteOps>、AI 客户端 stdio MCP 服务的 `command` / `args` 配置示例、`--remote` 可选与 `set_remote` 提示，以及自定义 PSK 由 AI 调用 `set_remote` 传入 `psk` 的说明，按 A/B 返回
- **退出设置**：返回启动器
- 界面语言跟随 `GIZLET_LANG`（`zh-CN` 中文，其他为英文）；字体取自 `GIZLET_FONT_DIR` 的 `GizletSans-*.ttf`
- 配置变更保存后，若服务正在运行会自动重启使其生效
- 备注：A/B 分别对应 Linux `BTN_EAST`/`BTN_SOUTH`，与 `gizlet input resolve` 默认映射一致

自动化测试参数（开发/验收用）：

```sh
remote-ops-settings --self-test
remote-ops-settings --screenshot /tmp/settings.png
remote-ops-settings --script "wait:8,down,a,shot:/tmp/edit.png,b,quit" --lang zh-CN
```

通过启动器验收（`gizlet start ID` 不传参数）：在 `$GIZLET_STATE_DIR/settings-test-script` 写入相同脚本内容的单行文本（属主设为服务用户），程序启动时读取并立即删除该文件，结束后在会话日志打印 `remote-ops-settings: script finished (...)`。脚本动作：`wait:N`、`up/down/left/right`、`a/b`、`shot:绝对路径`、`quit`。

实现注意：

- 界面字体按标题、正文、辅助文字分别以整数像素字号加载独立字体图集，并使用零/整数字距与整数坐标，避免 raylib 缩放造成笔画发糊
- 设置程序截图不使用 raylib 的 `TakeScreenshot`（它把文件名拼接到只读包目录），而是 `LoadImageFromScreen` + `ExportImage(绝对路径)`。
- 退出时不调用 raylib `CloseWindow`：在 Gizlet Runtime 1 的 raylib 6.0 DRM 后端中该调用会触发 SIGBUS（退出码 135）；直接返回 0 由进程退出释放 DRM master 与描述符，启动器可正常收回屏幕。

## 配置格式

`$GIZLET_STATE_DIR/config`（0600，`key=value`）：

```ini
listen=0.0.0.0:8022
psk=
```

- `listen`：IPv4:port，端口 1024–65535；缺失或文件不存在时使用 `0.0.0.0:8022`
- `psk`：空表示不传 `--psk`，使用 RemoteOps 内置默认密钥；非空表示传给 `remote-ops-agent --psk`
- 非法配置会使服务回退默认值并在日志里输出警告

## 远程安装游戏与应用（配套 App）

Gizlet OS 不允许服务声明 `permissions`，服务也没有 `GIZLET_BROKER` / `GIZLET_HOST_SOCK`；服务的 `capabilities` 仅允许三个网络内核能力，不能用于安装软件包。因此安装由配套 App [`apps/remote-ops-installer`](../../apps/remote-ops-installer/README.md)（ID `io.github.jark006.remote-ops-installer`，`kind = "app"`，`permissions = ["packages.manage"]`）完成：

1. 安装配套 App 的 `.gzl` 包。
2. 在启动器里对本 App 按 Y 打开详情，开启 **管理软件包** 权限。
3. 启动本应用并保持前台（监听 `127.0.0.1:18023`；按 B 退出）。
4. 通过 RemoteOps 执行包内辅助命令：

   ```sh
   # 通过 RemoteOps exec 在掌机上执行；本地 .gzl 需服务用户可读
   # 可先用 RemoteOps upload_file 上传到 $GIZLET_STATE_DIR/ 再执行
   # 包目录不在 PATH 中，需用 $GIZLET_SERVICE_DIR 或完整路径
   "$GIZLET_SERVICE_DIR/bin/remote-ops-install" --status
   "$GIZLET_SERVICE_DIR/bin/remote-ops-install" /path/to/game.gzl
   "$GIZLET_SERVICE_DIR/bin/remote-ops-install" --store gizlet.io/<owner>/<slug> [--dev]
   ```

- 本地 `.gzl` 由 App 暂存到 `/home/remote-ops-installer/` 并调用 `gizlet host pkg install ... --json`；仅支持游戏/应用（`kind = "app"`），服务与 runtime 会被 OS 拒绝。
- `--store` 调用 `gizlet store install LINK [--dev]`，确认后加入 Store 下载队列异步安装；仅支持 Store 应用，不支持服务。
- 每次安装都会在屏幕顶部弹出确认条：按随机方向键序列再按 A 确认，B 或 Home 取消。无 `/dev/gizlet-osd` 确认条时，本地 host 安装会失败。
- `remote-ops-install` 默认端口 18023，可用 `--port` 或 `REMOTE_OPS_INSTALLER_PORT` 修改；连接失败时会提示先在掌机打开远程安装器 App。
- App 必须由用户手动启动并保持前台，不能像服务一样常驻后台；安装需要有人在掌机上确认。

## 权限与安全说明

依据 Gizlet OS 服务模型，本服务以**专用非 root 用户**（UID 20000+）运行，没有声明内核 capabilities，也没有 `GIZLET_BROKER`：

- 只做普通用户权限内的文件和命令操作；无法执行需要 root 的操作（如挂载、写系统目录、重启设备、读取 root-only 路径）
- 监听 8022 属于非特权端口，无需额外 capability
- 服务不能声明 `permissions`，也不持有 `GIZLET_HOST_SOCK`；安装软件包只能走上面的配套 App（需要用户在 app 详情手动授予 `packages.manage` 并在每次安装时屏幕确认）
- RemoteOps 协议数据明文传输，`--psk` 仅验证握手；建议在设置中配置自定义 PSK，并在 proxy 侧由 AI 调用 `set_remote` 时传入相同的 `psk`（v2.1.0 起 proxy 不再提供 `--psk` 启动参数）
- 如使用自定义端口，请在电脑 AI 客户端的 RemoteOps MCP 中为 `--remote`（例如 `"--remote", "192.168.43.201:<port>"`）或 `set_remote` 使用相同端口；省略 `--remote` 时，由 AI 调用 `set_remote` 设置目标 IP 和端口

## 临时以 root 运行（仅本次开机）

Gizlet 服务本身无法获得 root。需要临时以 root 运行 Agent 时（例如排查 root-only 文件、挂载或重启操作），在掌机上以 root 执行 `scripts/root-agent.sh`：它会停止 Gizlet 管理的非 root 服务，并用 `systemd-run` 启动 root 瞬态单元 `remote-ops-root`，复用当前 profile 的 `config`（`listen` / `psk`）。脚本只影响本次开机，重启后瞬态单元消失，Gizlet 服务按原有开机设置恢复非 root 运行。

```sh
# 在电脑侧通过 root SSH 直接执行（密码 0）：
ssh root@192.168.43.201 'sh -s -- start' < scripts/root-agent.sh
ssh root@192.168.43.201 'sh -s -- status' < scripts/root-agent.sh
ssh root@192.168.43.201 'sh -s -- stop' < scripts/root-agent.sh
```

- `start`：停止 `gizlet-service-io.github.jark006.remote-ops.service`，启动 root 瞬态单元；若原服务未运行则不会在 `stop` 时自动拉起
- `stop`：停止 `remote-ops-root`；若 `start` 前 Gizlet 服务在运行，则重新启动它恢复非 root 运行
- `status`：显示 root 瞬态单元、Gizlet 服务与 `remote-ops-agent` 监听状态
- 脚本通过 `/proc`、`systemctl` 和 `ss` 操作，需在掌机上以 root 执行；修改配置仍建议用设置程序或编辑 profile 下的 `config`
- 安全提示：root Agent 可通过局域网执行任意 root 命令，请务必设置自定义 PSK，并在调试结束后立即执行 `stop` 或重启掌机

## 第三方内容与来源

- `vendor/remote-ops-agent-arm64-linux`：RemoteOps v2.1.0 的 `remote-ops-agent-arm64-linux`（静态 aarch64 ELF，MIT License，SHA-256 `f2c7447f5970a789cd5905b52392ce28ea650a02aafc981833a53faf309a74a2`，与上游 `Releases/v2.1.0/SHA256SUMS` 一致），许可证见 `packaging/licenses/RemoteOps-MIT.txt`
- `third_party/raylib/`：raylib 6.0 头文件（`raylib.h`）和官方 release 的 Linux ARM64 `libraylib.so.600`（仅用于链接；设备运行时由 Gizlet Runtime 1 提供同名库）；许可证见 `third_party/raylib/LICENSE`

## C++23 重写验证（2026-12-18）

- `./scripts/dev.sh test` 通过：主机配置/脚本测试、交叉编译、打包和包结构校验
- 在目标机临时执行确认：`remote-ops-service` 静态运行，能读取默认/自定义配置并向 agent 传递参数；`remote-ops-settings` 仅依赖 `libraylib.so.600`、`libm.so.6`、`libc.so.6` 和动态加载器，不依赖动态 `libstdc++`
- 已通过 `gizlet install` 重新安装 `.gzl`：服务 `running`、开机启动开启；`gizlet start` 交屏运行设置程序并正常退出
- 640×480 真机截图确认：主界面、使用说明与屏幕键盘字体渲染清晰，无重叠或溢出；使用说明页按 AI 客户端 stdio MCP 配置展示 `command: remote-ops-proxy` 与 `args: ["--remote", "<device-ip>:8022"]`，并注明 `--remote` 可选、省略后可由 AI 调用 `set_remote` 设置 IP/端口

## 真机验证记录（2026-12-18，R36S / Gizlet OS v0.21.1）

- 0.1.0 首次安装成功替换了 `/tmp` 下的临时 agent：服务 `running`、`starts at boot: yes`、UID 20002、capabilities 无，进程为 `remote-ops-agent --listen 0.0.0.0:8022`，`ss` 确认监听 `0.0.0.0:8022`
- 2.0.1 升级安装成功（保留原有 `config`、开机设置与运行状态）；`gizlet service list` 显示 `2.0.1 running enabled`
- RemoteOps `remote_probe`（192.168.43.201:8022）连接成功，agent 2.0.1、协议 v4
- `gizlet start io.github.jark006.remote-ops` 交屏成功，设置程序退出码 0，启动器正常恢复；640×480 中文界面截图确认主界面显示 `v2.0.1` 与六项菜单，“使用说明”页显示 <https://github.com/jark006/RemoteOps>、stdio MCP 的 `command` / `args` 示例与自定义 `--psk` 提示，A/B 返回并可从“退出设置”项退出
- 通过界面将监听端口 8022 改为 18022：配置写入 `config`，服务自动重启并改听 18022；再通过界面改回 8022 成功
- 通过界面“停止服务 / 启动服务”确认状态切换、PID 更新与 toast 提示正常
- 临时写入 `/data/device/settings/power.ini` 关闭空闲休眠以便联调，测试后已删除恢复默认；`/tmp/remote-ops` 与测试截图已清理

未覆盖：真机重启后的自启动实测、物理手柄按键输入（界面操作通过启动器脚本驱动）、自定义 PSK 保存后的 RemoteOps 握手、Store 上架安装。

## 远程安装实现验证（2026-12-18）

- `./scripts/dev.sh test` 通过：主机配置/脚本测试、`tests/install_ctl_test.py`、aarch64 交叉编译、打包与包结构校验；新包包含 `bin/remote-ops-install`。
- 真机安装更新后的服务包与配套 App `io.github.jark006.remote-ops-installer` 后，服务 `2.0.1` 正常运行且 8022 监听；服务用户通过 `remote-ops-install` 经安装器 App 的 `packages.manage` host API 和屏幕确认条成功安装测试应用（详见 [apps/remote-ops-installer/README.md](../../apps/remote-ops-installer/README.md) 的真机验证记录）。验证后已卸载测试应用并清理测试产物。
- 未覆盖：真实 Store 链接的确认/下载队列、实体按键确认条、在启动器界面手动授予权限。

## RemoteOps 2.1.0 更新验证（2026-12-20）

- 上游 `Releases/v2.1.0/remote-ops-agent-arm64-linux` 已替换到 `vendor/`，SHA-256 与上游 `SHA256SUMS` 一致（`f2c7447f5970a789cd5905b52392ce28ea650a02aafc981833a53faf309a74a2`）
- v2.1.0 将 proxy 的自定义密钥从启动参数移到运行期 `set_remote(ip, port, psk?)`；agent 仍支持 `--psk`，服务入口参数不变。设置程序“使用说明”与本文档已同步该说明
- `./scripts/dev.sh test` 通过：主机 config/script/install_ctl 测试、aarch64 交叉编译、生成 `dist/io.github.jark006.remote-ops-2.1.0-aarch64-unknown-linux-gnu-lite.gzl`（SHA-256 `c196054134a680dd6fef66644f8d90c3fade30ce07366d6f33d7c399c12de04c`）并通过 `scripts/verify.py`
- 掌机临时端口验证（未替换服务）：上传 vendor agent 到 `/tmp` 运行，`--version` 输出 `2.1.0 (20100) g398daad`，`--self-check` 报告协议 v4、`aarch64-unknown-linux-musl` 与上游 source SHA；以 `--listen 0.0.0.0:18022 --psk <test-psk>` 启动后，proxy 通过 `set_remote(192.168.43.201, 18022, psk)` 与 `remote_probe` 握手成功，`agent_info` 返回 2.1.0、`custom_psk: true`、`psk_fallback: false`；随后终止临时进程、清理 `/tmp` 并恢复 8022 连接
- 掌机（Gizlet OS v0.27.0）真机升级安装成功：`gizlet install` 后 `gizlet service list` 显示 `2.1.0 running enabled`，服务 PID 5747、仍以 UID 20002 运行且无 capabilities，`ss` 确认监听 `0.0.0.0:8022`；原有 `config`（`listen=0.0.0.0:8022`、空 `psk`）与开机启动设置保留，包内 agent 与 settings 哈希与构建产物一致；RemoteOps 重新连接成功，`remote_probe` / `agent_info` 返回 agent 2.1.0、协议 v4、`custom_psk: false`、`psk_fallback: false`
- 未执行：设置程序真机截图与按键交互复验（验证时掌机屏幕由 `io.github.jark006.remote-ops-installer` App 占用，`gizlet start` 提示需改用 `gizlet run`）；本次界面改动仅为使用说明页一行文案，已通过交叉编译并确认新文案编入二进制
- 配套安装器 App 真机复验：在 Gizlet OS v0.27.0 下由服务用户（UID 20002）经 RemoteOps `exec` 执行 `remote-ops-install ./sdk-demo.gzl`，按屏幕确认条序列 `↑ ↓ ↓ A` 后成功安装 `apps/sdk-demo` 构建包（`io.github.jark006.gizlet-sdk-demo 0.1.0`），暂存文件自动清理；验证后已卸载并清理临时工具与测试包（详见 [apps/remote-ops-installer/README.md](../../apps/remote-ops-installer/README.md)）

## 已知边界

- 本项目仅用于本地调试，不计划发布到 Gizlet Store，因此不准备商店图标、封面、截图、about 等元数据与发布工作流
- 设置程序的自动化 hook 与跳过 `CloseWindow` 的行为仅用于开发/验收，如后续更换 Runtime 或 raylib 版本可重新评估
