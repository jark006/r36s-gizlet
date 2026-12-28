# SDK 开发基线检查

执行日期：2026-12-29。工作包性质：P06 前的工具与依赖研究，不是游戏工程或阶段验收。检查时仓库 HEAD 为 P01 提交 `30609b3`，SDK 源码无改动。

实际执行：在 `sdk/` 运行 `./scripts/test.sh`，退出码 0。

| 检查 | 实际结果 |
| --- | --- |
| 主机逻辑 | 8 项通过：环境、固定步长、原子保存／高分、3D 数学、输入采样、官方 C ABI 映射、菜单、UTF-8／图标 |
| 主机真实渲染 | 4 项通过：字体／菜单／截图、3D 离屏合成、主循环／截图、可选音频合成；本次有 WSLg 显示环境，未跳过 |
| aarch64 SDK 构建 | 测试脚本完成交叉编译检查，退出码 0 |
| 测试汇总 | `8 tests passed`、`4 tests passed`、`sdk tests ok` |

真机只读检查通过 RemoteOps 的 `set_remote` → `environment` → `sh_exec` 执行，地址 `192.168.43.201:8022`。确认设备为 Debian 13.7、内核 `7.1.2-gizlet-r36s`、Gizlet OS v0.36.0、`aarch64-unknown-linux-gnu lite`，Launcher 会话已运行。此时 `MemAvailable` 约 510 MiB，`/var/lib/gizlet` 可用约 789 MiB；这些是瞬时环境读数，不是游戏内存预算。设备没有 `rg`，后续设备脚本应使用已核实存在的基础工具。

没有安装或运行“能源岛”，没有测量游戏帧耗时、游戏存档、物理按键或听感。后续 P06 必须在新游戏实际场景重验。
