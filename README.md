# Gizlet 应用与游戏开发工作区

专门用于 Gizlet OS 应用、游戏与服务开发的独立工作区。旧 R36S 系统（DarkOSRE）的开发流程与代码保留在 `/home/jark006/r36s-workspace`，两者互不影响。

## 开始开发前

1. 阅读官方 Agent 开发说明：[Gizlet skill 指南](https://gizlet.cc/blog/skill-for-agents)
2. 查阅本仓库整理的资料与索引：[docs/gizlet.md](docs/gizlet.md)
3. 按官方要求从 [gizlet/skill](https://github.com/gizlet/skill) 读取 `skills/gizlet-dev/SKILL.md` 及同一提交下的参考文档与脚本。
4. 准备上架或更新 Gizlet Store 前，按 [发布流程与约束](docs/release.md) 执行交付物、验收和发布后核对。

## 当前测试设备

- 地址：`192.168.43.201`（SSH `root`，端口 22；RemoteOps 服务 `io.github.jark006.remote-ops` 监听 8022）
- 系统：Gizlet OS v0.27.0（Debian 13 trixie，内核 7.1.2-gizlet-r36s，`aarch64-unknown-linux-gnu`、`tier: lite`）
- 应用通过 `gizlet` CLI 安装与运行，设备上无编译器，需在主机交叉编译或按官方 skill 构建 `.gzl` 包。

## 目录索引

| 路径 | 内容 |
| --- | --- |
| [docs/gizlet.md](docs/gizlet.md) | 官方文章链接、skill / 仓库 / 文档索引、开发流程、Schema 1–5 与运行环境契约 |
| [docs/release.md](docs/release.md) | Gizlet Store 发布路线、商店素材、资源槽、验收门槛、上传与发布后核对 |
| [docs/device-testing.md](docs/device-testing.md) | 掌机真机验证经验：硬件 OSD 安装确认条、虚拟手柄应答与 root SSH 配合 |
| [sdk/](sdk/README.md) | C++23 + raylib 6 + 官方 device-input 的 Gizlet 共享基础组件：输入、2D/3D、字体、菜单、音频、存档与主循环 |
| [apps/sdk-demo](apps/sdk-demo/README.md) | 使用 SDK 的 3D 示例应用，同时作为新应用/游戏的项目起点模板 |
| [apps/remote-ops-installer](apps/remote-ops-installer/README.md) | 配套 App `io.github.jark006.remote-ops-installer`：`packages.manage` 权限下的远程安装代理 |
| [games/scrap-storm](games/scrap-storm/README.md) | Gizlet 游戏 `io.github.jark006.scrap-storm`：废铁磁暴（由旧 `r36s-workspace` 移植） |
| [services/remote-ops](services/remote-ops/README.md) | Gizlet 服务 `io.github.jark006.remote-ops`：RemoteOps Agent 后台服务、设置程序与 `remote-ops-install` 辅助命令 |

## 快速开始

```sh
(cd sdk && ./scripts/test.sh)                  # SDK 主机测试 + aarch64 交叉编译检查
(cd apps/sdk-demo && ./scripts/dev.sh test)    # 示例自测、打包与 .gzl 校验
(cd apps/sdk-demo && ./scripts/dev.sh run)     # 桌面运行示例（需要显示环境）
(cd apps/remote-ops-installer && ./scripts/dev.sh test)  # 配套安装器 App 测试与打包
```
