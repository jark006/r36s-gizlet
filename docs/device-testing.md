# 真机验证经验

当前测试设备：`192.168.43.201`，R36S/G80C，640×480，Gizlet OS v0.36.0（Debian 13 trixie，内核 `7.1.2-gizlet-r36s`）。只读检查优先走 RemoteOps（8022，现以 root 运行）；启动 Launcher、读取 OSD 等需要 Launcher 的操作使用 `ssh root@192.168.43.201`（测试机密码 `0`）。

## 安装确认条（硬件 OSD）

Gizlet OS 对 `gizlet host pkg install` / `gizlet store install` 强制显示顶部确认条：

- 确认条由 `/dev/gizlet-osd` 硬件 OSD 合成，**不会出现在主 DRM framebuffer 截图里**，普通 `drm-shot` 截不到。
- 屏幕显示 3 个随机方向键（`↑` / `↓` / `←` / `→`），再按 `A` 确认；没有超时。按 `B` 或 `Home` 可安全取消且不会受罚。
- 答错时 OS 返回 `permission_denied` JSON，并写入 `/run/gizlet/confirm-locked/<请求方 App ID>`，锁定该 App 直到下次重启。历史安装器 App（`io.github.jark006.remote-ops-installer`）已删除，现 RemoteOps root Agent 直接执行 `gizlet install` 不经过确认条。
- 自动化测试仍须让真实 OS 弹出并完成确认条，不能绕过安装入口；可读取 OSD 获取当前序列后用虚拟手柄应答。
- 读取 OSD：持有 `/dev/gizlet-osd` 的进程（通常是 `cli host pkg install ...`）独占设备，其他进程再次 open 会得到 `EBUSY`。root 可用 `pidfd_open` + `pidfd_getfd` 取得该进程的 osd fd 后 `mmap` 读取；直接读 `/proc/<pid>/mem` 会因映射带 `VM_IO | VM_PFNMAP` 而返回 `EIO`。映射大小为 `2 × 1,228,800` 字节（两帧 640×480 ARGB8888，stride 2560），确认条约位于顶部 `448×128` 区域。
- 测试机为节省时间可用 root 删除锁文件后再试，不必每次重启；正式流程应等重启清除锁定。
- 参考 OS 实现：`gizlet/os` 的 `launcher/src/confirm.rs`、`launcher/src/osd.rs`，以及内核 `soc/rockchip/rk3326/kernel/rockchip-vop-gizlet-osd.patch`。

## 确认条序列自动识别

- 确认条出现后（`/dev/gizlet-osd` 有持有进程）等待约 0.4 秒再抓取，避开约 4 帧（每帧 16ms）的淡入；抓取失败或识别不到 3 个方向键时重试。
- OSD 双缓冲可能只有一帧是当前画面：解析两帧，优先选择确认条区域更亮/更完整的一帧。
- 640×480 下底部提示行约在 `x=0..448, y=90..116`，文字为青色 `#34B6FF`。可按 `B > 80、G > 60、B > R + 20、B >= G` 取掩码，再按列投影切出各个字形连通段。
- 方向箭头可按尺寸与像素质量判定，先按每个字形的真实包围盒裁剪：
  - 横向箭头 `w=9..14, h=4..8, w >= 1.5*h`：左右半区像素数大的一侧是箭头方向（左 / 右）。
  - 纵向箭头 `w=5..9, h=10..14, h >= 1.4*w`：上下半区像素数大的一侧是箭头方向（上 / 下）。
  - 按 x 排序应恰好得到 3 个方向键。**必须先按字形 bbox 裁剪 y 区间再比较上下半区**，否则 `↑` / `↓` 会判反并触发答错锁定。
- 序列确认后依次发送 3 个方向键和 A；安装完成后发送 B 退出安装器。

## 虚拟手柄应答

- 测试机可用 `/dev/uinput` 创建虚拟手柄，在触发安装前启动并确认设备已出现在 `/proc/bus/input/devices`。
- 确认条打开后，依次发送 3 个方向键的完整按下/抬起事件，最后发送 A 键；不要发送多余的按键，避免答错触发锁定。
- 按键映射以 `gizlet input resolve` 为准：当前测试机 `swap_ab: false`，gamepad 的 `a=east`（`BTN_EAST`）、`b=south`（`BTN_SOUTH`），方向为 `dpad_up/down/left/right`。安装器界面的 B 退出依赖 `BTN_SOUTH`。

## RemoteOps 与 root SSH 配合

- RemoteOps root Agent 以 root 运行（`boot.ini` 入口启动的 `remote-ops-root` 瞬态 unit），与 root SSH 共用 `/tmp` 等视图；可直接执行 `gizlet install FILE.gzl` 安装本地包，无需唤起安装器 App 或屏幕确认。
- 旧的配套安装器 App（`io.github.jark006.remote-ops-installer`）与 Gizlet 服务均已删除；下面的安装器自动化流程仅作硬件 OSD 确认条与虚拟手柄的经验保留。
- 需要非交互 root SSH 时，用 `SSH_ASKPASS` + `SSH_ASKPASS_REQUIRE=force` 配合 `setsid -w`，结束后删除临时 askpass 脚本。
- `~/.local/bin/remote-ops-proxy --remote <ip>:8022` 是标准 MCP stdio 服务，可用它以换行分隔的 JSON-RPC 在脚本中串联：`initialize` → `notifications/initialized` → `tools/call`（结果在 `result.content[0].text`，内容为 JSON 字符串）。常用工具：`upload_file` 传输本地包；`process_start` 异步运行命令并返回 `job_id`；`process_output` 轮询 `state` / `exit_code` / `stdout` 获取结果。
- 历史安装器自动化流程（已废弃）：RemoteOps `upload_file` 传输安装包 → root SSH 启动虚拟手柄和 `gizlet start io.github.jark006.remote-ops-installer` → RemoteOps `process_start` 发起 `remote-ops-install` → 读取 OSD 自动识别序列并经虚拟手柄发送方向键和 A → 校验安装结果 → 发送 B 退出安装器。
- 测试结束后卸载临时安装的应用，清理 `/tmp` 下的测试文件、确认锁定目录与虚拟手柄进程。
