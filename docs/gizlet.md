# Gizlet 开发资料索引

Gizlet OS 的官方 Agent 开发说明与相关仓库索引。以下内容整理自官方文章，供后续为 Gizlet 开发或移植程序时查阅。

## 官方说明

- 原文：<https://gizlet.cc/blog/skill-for-agents>（规范地址 <https://gizlet.io/blog/skill-for-agents>，更新于 2026-12-13，Markdown 版可在链接后加 `.md`）
- 主题：Gizlet skill 是什么、各仓库放什么、如何与用户确认目标、开发并发布到 Gizlet Store

## Gizlet skill

仓库：<https://github.com/gizlet/skill>，包含三个 skill：

| Skill | 用途 | 入口 |
| --- | --- | --- |
| `gizlet-dev` | 设计、构建、打包、发布游戏或应用；准备商店页与美术；检查与升级已有项目 | `skills/gizlet-dev/SKILL.md` |
| `gizlet-flash` | 识别 TF 卡并通过命令行安装/更新 Gizlet OS | — |
| `gizlet-desktop` | 在 macOS/Windows 安装 Gizlet Launcher | — |

`references/`、`scripts/`、`assets/` 路径都相对 `skills/gizlet-dev/`。默认分支提交确定后，从同一提交读取指南、模板和脚本，按用户语言交流，不要让用户安装任何东西。若无法访问 GitHub，如实告知用户。

## 仓库索引

| 仓库/文档 | 内容 |
| --- | --- |
| [gizlet/skill](https://github.com/gizlet/skill) | skill、指南、模板、项目检查脚本 `scripts/check-project.py`、Store CI 模板 |
| [gizlet/gizlet](https://github.com/gizlet/gizlet) | Store 与 gizlet.io API；[docs/gizlet-toml.md](https://github.com/gizlet/gizlet/blob/main/docs/gizlet-toml.md) 定义 `gizlet.toml` 与包 manifest |
| [gizlet/os](https://github.com/gizlet/os) | Gizlet OS 与 Launcher；[runtime/README.md](https://github.com/gizlet/os/blob/main/runtime/README.md) 说明应用可依赖的运行时 |
| [gizlet/overeaten](https://github.com/gizlet/overeaten) | Rust + raylib 3D 游戏，参考 2D、输入、构建、发布 |
| [li3g/little-prince](https://github.com/li3g/little-prince) | Rust + raylib 3D 游戏，参考 3D 与画质设置 |
| [gizlet/flutter_gizlet](https://github.com/gizlet/flutter_gizlet) | 用 flutter-pi 打包 Flutter 应用，提供 `GizletMediaSession` |
| [gizlet/live](https://github.com/gizlet/live) | Flutter 应用，参考焦点导航、手柄输入、媒体播放、CI 与发布 |
| [gizlet/tailscale](https://github.com/gizlet/tailscale) | 带独立设置程序的后台服务示例 |

相关文章：

- [Agent 仓库地图](https://gizlet.io/blog/agent-repo-map)：13 个共享运行时
- [Gizlet OS 架构](https://gizlet.io/blog/gizlet-os-architecture)：掌机系统与应用层
- [第一个 Gizlet](https://gizlet.io/blog/your-first-gizlet-in-one-sentence)
- [gizlet.toml 字段参考](https://gizlet.io/blog/agent-gizlet-toml)
- [运行时契约](https://gizlet.io/blog/agent-runtime)
- [选择技术栈与示例](https://gizlet.io/blog/choose-a-stack)
- [从本机发布](https://gizlet.io/blog/agent-local-publish)

## 开发流程要点

1. **先读 skill**：解析 `github.com/gizlet/skill` 默认分支提交，从同一提交读取指南、模板、脚本。
2. **询问目标**：首个回复就提问（最多三个），只问会改变项目的问题：做什么、给谁、想要什么感受、单次游玩时长；用户说"你决定"时给出自洽方向并说明假设。未指定掌机型号时默认 R36S；在 640×480（R36S）与 1024×768（R36MAX2）测试方向键、A/B。参考 `references/decision-tree.md`、`references/design.md`。
3. **写清目标并等待确认**：一段一分钟可读完的目标说明（做什么、给谁和何时用、第一版范围与不做的内容、目标设备与技术栈、桌面/CI/商店如何验证、哪些必须真机验证、发布位置、全部假设）。只有明确同意才开工；确认后的目标记入项目的 `README.md` 或 `AGENTS.md`。
4. **搭建与构建**：
   - 复用已包含该 Gizlet 的目录，否则在无关检出之外新建独立 Git 仓库（`main`）；首个提交是可运行骨架，含 `README.md`、`AGENTS.md`、`gizlet.toml` 和用户选择的许可证。见 `references/project-setup.md`。
   - 技术栈依据 `references/development.md`：2D 与轻量 3D 用 Rust + raylib；手柄优先应用用 Flutter + flutter_gizlet；后台服务需配套设置程序。
   - 项目提供 `./scripts/dev.sh run`、`build`、`test`、`package [TARGET...]`；`.gzl` 输出到 `dist/`，版本取自 `gizlet.toml`。`kind = "runtime"` 项目省略 `run`。
   - 应用和服务以专用非 root UID 运行。公共资产共享用 `GIZLET_SHARED_DIR`（`references/shared-downloads.md`）；后台播放需在 TOML 声明 `background = ["audio"]` 并同步到每个 manifest，见 `references/background-audio.md`。
5. **交付物**：

   | 目标/项目 | 交付内容 |
   | --- | --- |
   | 掌机 | 先构建 Gizlet OS 包：`aarch64-unknown-linux-gnu`、`tier = "lite"`；完整流程含存档与退出需真机测试 |
   | 可上网页的应用 | `wasm32-unknown-emscripten`、`tier = "full"`、`entry = "index.html"`；`./scripts/dev.sh web` 与 `test-web`，见 `references/distribution.md` |
   | 需要硬件或 runner | 在 README 说明为何不能在浏览器运行；JS/TS 用 `runner = "github.com/gizlet/runtime-bunjs"`；PortMaster 与模拟器见 `references/runtimes.md` |
   | Windows / macOS | 可选 `.gzl` 与独立安装包，见 `references/desktop-packages.md` |
   | `kind = "runtime"` | 交付 Schema 3 `rootfs`；runner 需要 `entry`，仅挂载依赖可省略并提供 `mount_names`；不需要 web 包或桌面安装包 |

   runner 驱动的游戏仍是 `app`，按声明输出 `"schema": 3`、`"kind": "app"` 及 `platform`、`runner`、`runtimes`、`args`、`payload`。
6. **商店页**（应用含 runner 游戏；服务可省略封面、截图、控制说明与 about 页；共享运行时不进 discover，可省略图标）：
   - `description` 一至两句、不超过 500 字符，先写体验；添加简体中文 `descriptions`（名称翻译时加 `names`）及其他 UI 语言。
   - 美术：至少 512×512 全出血图标、至少 1280×720 的 16:9 封面、同一 UI 语言下 3–8 张真实 4:3 截图（1024×768）、`color`（`#RRGGBB`）。
   - `controls` 与实际按键一致（简体中文动作名），`about` 页含英文与简体中文。
   - 按实际显示尺寸检查美术；打包后用 Python 3.11+ 运行 skill 目录下 `python3 scripts/check-project.py PROJECT_DIR`，同时在 `gizlet.toml` 与 `dist/*.gzl` manifest 中修复错误。见 `references/store-listing.md`。
7. **发布**：
   - 顶层 `hosted` 标识托管项目；调用 `store-channels.yml` 的 workflow 标识 GitHub Releases；两者都没有时问一次并记录选择。一个 ID 只保留一条发布路线。
   - 本机发布：`references/release-local.md`，用 skill 的 `scripts/gizlet-publish.py login`，让用户在浏览器核对并允许发布，绝不索要密码。新托管项目先确定 slug 后运行一次 `create SLUG`。也可 `--repo github.com/<owner>/<repo>` 上传。
   - 基础版本留在 `gizlet.toml`；`upload` 预留构建号并更新本地 `manifest.json` 与 `CHECKSUMS` 后上传全部声明的包；`status` 检查；用户要求发布稳定版时用 `stable --tag TAG` 指向就绪构建，旧 ready tag 可用于回滚。
   - GitHub Releases：`assets/store-ci.yml`、`references/release-github.md`；推 `main` 生成 dev release，`main` 上匹配 `v<version>` 的 tag 触发正式发布；验证 Store 中 `channels.stable`。
   - 核对 `ready`、各目标与通道的 `/install` 结果（含 `runtimes[]`），把安装链接交给用户；有 **Play online** 时一并测试并提供链接。
8. **如实汇报**：说明在桌面、CI、Store 验证了什么，哪些仍需真机（实体按键、屏幕可读性、声音、存档）；不声称未执行的设备测试。

本工作区后续游戏和应用的发布默认采用本机 hosted 路线，完整交付物、验收门槛与发布后核对见 [发布流程与约束](release.md)。

## 运行环境约定

- 输入：使用 `gizlet/device-input` 处理键盘、手柄与 `GIZLET_SWAP_AB`。
- 语言：读取 `GIZLET_LANG`。
- 存档：放在 `GIZLET_SAVE_DIR`。
- 共享资产（同应用跨 profile 的公共下载）：`GIZLET_SHARED_DIR`。
- 后台音频：`background = ["audio"]`。
- 真机验证：硬件 OSD 安装确认条、虚拟手柄应答等经验见 [device-testing.md](device-testing.md)。

## 与本工作区的关系

本工作区专门用于 Gizlet OS（掌机 192.168.43.201 当前运行 Gizlet OS v0.27.0）的应用与游戏开发，技术栈与流程以官方 Gizlet skill 为准。旧 R36S 系统的 C++23/SDL2/GLES 与 Ports 开发保留在独立仓库 `/home/jark006/r36s-workspace`，两个仓库互不影响。

- [sdk/](../sdk/README.md)：对旧 `r36s-workspace/runtime` 的移植/重实现，基于 raylib 6.0 与官方 `device-input`，提供输入、2D/3D、Gizlet Sans 字体、菜单、音频、存档和主循环。
- [apps/sdk-demo](../apps/sdk-demo/README.md)：使用 SDK 的 3D 示例应用，可复制作为新项目起点。
