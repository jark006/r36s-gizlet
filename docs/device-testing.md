# 真机验证经验

当前测试设备：`192.168.43.201`，R36S/G80C，640×480，Gizlet OS v0.27.0（Debian 13 trixie，内核 `7.1.2-gizlet-r36s`）。只读检查优先走 RemoteOps（8022）；安装、启动 Launcher、读取 OSD 等需要 root/Launcher 权限的操作使用 `ssh root@192.168.43.201`（测试机密码 `0`）。

## 安装确认条（硬件 OSD）

Gizlet OS 对 `gizlet host pkg install` / `gizlet store install` 强制显示顶部确认条：

- 确认条由 `/dev/gizlet-osd` 硬件 OSD 合成，**不会出现在主 DRM framebuffer 截图里**，普通 `drm-shot` 截不到。
- 屏幕显示 3 个随机方向键（`↑` / `↓` / `←` / `→`），再按 `A` 确认；没有超时。按 `B` 或 `Home` 可安全取消且不会受罚。
- 答错时 OS 返回 `permission_denied` JSON，并写入 `/run/gizlet/confirm-locked/<请求方 App ID>`，锁定该 App 直到下次重启。安装器 App 的 ID 是 `io.github.jark006.remote-ops-installer`。
- 自动化测试仍须让真实 OS 弹出并完成确认条，不能绕过安装入口；可读取 OSD 获取当前序列后用虚拟手柄应答。
- 读取 OSD：持有 `/dev/gizlet-osd` 的进程（通常是 `cli host pkg install ...`）独占设备，其他进程再次 open 会得到 `EBUSY`。root 可用 `pidfd_open` + `pidfd_getfd` 取得该进程的 osd fd 后 `mmap` 读取；直接读 `/proc/<pid>/mem` 会因映射带 `VM_IO | VM_PFNMAP` 而返回 `EIO`。映射大小为 `2 × 1,228,800` 字节（两帧 640×480 ARGB8888，stride 2560），确认条约位于顶部 `448×128` 区域。
- 测试机为节省时间可用 root 删除锁文件后再试，不必每次重启；正式流程应等重启清除锁定。
- 参考 OS 实现：`gizlet/os` 的 `launcher/src/confirm.rs`、`launcher/src/osd.rs`，以及内核 `soc/rockchip/rk3326/kernel/rockchip-vop-gizlet-osd.patch`。

## 虚拟手柄应答

- 测试机可用 `/dev/uinput` 创建虚拟手柄，在触发安装前启动并确认设备已出现在 `/proc/bus/input/devices`。
- 确认条打开后，依次发送 3 个方向键的完整按下/抬起事件，最后发送 A 键；不要发送多余的按键，避免答错触发锁定。
- 按键映射以 `gizlet input resolve` 为准：当前测试机 `swap_ab: false`，gamepad 的 `a=east`（`BTN_EAST`）、`b=south`（`BTN_SOUTH`），方向为 `dpad_up/down/left/right`。安装器界面的 B 退出依赖 `BTN_SOUTH`。

## RemoteOps 与 root SSH 配合

- RemoteOps 服务以 UID 20002 运行；其 `/tmp` 与 root SSH 的 `/tmp` 视图不同，需要双向共享的文件放在服务状态目录 `$GIZLET_STATE_DIR`。
- 需要非交互 root SSH 时，用 `SSH_ASKPASS` + `SSH_ASKPASS_REQUIRE=force` 配合 `setsid -w`，结束后删除临时 askpass 脚本。
- 测试结束后卸载临时安装的应用，清理服务状态目录中的上传包/临时工具、`/tmp` 下的测试文件、确认锁定目录与虚拟手柄进程，并保留服务原有的 `config`。
