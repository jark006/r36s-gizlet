# Gizlet 开发资料索引

Gizlet OS 的官方 Agent 开发说明与相关仓库索引。以下内容整理自官网文章与 `gizlet/skill`，最近核对日期为 2026-12-29：官网文章更新至 2026-12-27，`gizlet/skill` 默认分支提交为 `662b75076cebcbc89ce2a69692c6822e8fbb6a76`（2026-12-26）。发布或升级前仍应重新解析默认分支提交，并从同一提交读取指南、模板与脚本。

## 官方说明

- 原文：<https://gizlet.cc/blog/skill-for-agents>（规范地址 <https://gizlet.io/blog/skill-for-agents>，更新于 2026-12-20；Markdown 版在链接后加 `.md`）
- 主题：`gizlet-dev` 用于规划游戏或应用、选择运行时与资源、测试不同屏幕并验证玩家可安装的 Store 构建；`gizlet-desktop` 打开或安装 macOS/Windows Launcher；`gizlet-flash` 只读检查系统卡
- 要点：用用户语言回复，只做用户要求的事；使用最新 skill 时固定默认分支当前提交，确保指南、模板与脚本同源

## Gizlet skill

仓库：<https://github.com/gizlet/skill>，包含三个 skill：

| Skill | 用途 | 入口 |
| --- | --- | --- |
| `gizlet-dev` | 设计、构建、打包、发布原创游戏或应用；准备 Store 卡片与美术；诊断卡顿和性能优化；检查与升级已有项目 | `skills/gizlet-dev/SKILL.md` |
| `gizlet-flash` | 只读检查系统卡；写入前确认掌机型号和卡，完整写入会擦除整张卡 | `skills/gizlet-flash/SKILL.md` |
| `gizlet-desktop` | 打开或安装 macOS/Windows 的 Gizlet Launcher | `skills/gizlet-desktop/SKILL.md` |

`references/`、`scripts/`、`assets/` 路径都相对 `skills/gizlet-dev/`。默认分支提交确定后，从同一提交读取指南、模板和脚本，按用户语言交流，不要让用户安装任何东西。若无法访问 GitHub，如实告知用户。

## 仓库索引

| 仓库/文档 | 内容 |
| --- | --- |
| [gizlet/skill](https://github.com/gizlet/skill) | skill 指南与模板；`scripts/check-project.py`、`scripts/gizlet-publish.py`、`scripts/github-ready.sh`；`assets/store-ci.yml`、`assets/hosted-ci.yml`；`assets/hosted-game`（WebAssembly 宿主）与 `assets/launcher-sample`（自定义主屏样例） |
| [gizlet/gizlet](https://github.com/gizlet/gizlet) | Store 注册表、公共 API 与网站；[docs/gizlet-toml.md](https://github.com/gizlet/gizlet/blob/main/docs/gizlet-toml.md) 定义 `gizlet.toml` 与 manifest，`docs/hosted-publish.md` 说明上传协议，`src/schema.ts` / `src/check.ts` 为校验实现 |
| [gizlet/gizlet-dashboard](https://github.com/gizlet/gizlet-dashboard)、[gizlet/gizlet-mirror](https://github.com/gizlet/gizlet-mirror)、[gizlet/status](https://github.com/gizlet/status) | Store 内容管理与博客编辑、区域反向代理与下载缓存、uptime 探测（status.gizlet.io） |
| [gizlet/os](https://github.com/gizlet/os) | Gizlet OS 与 Launcher；`runtime/README.md` 说明 Runtime 1 库与字体，`launcher/README.md` 说明 CLI、自定义主屏、打印与 AI；掌机识别见 [gizlet.io/install](https://gizlet.io/install) |
| [gizlet/macos](https://github.com/gizlet/macos)、[gizlet/windows](https://github.com/gizlet/windows)、[gizlet/card-tool](https://github.com/gizlet/card-tool) | macOS（Swift/SwiftUI）与 Windows（WinUI 3）Gizlet Launcher，以及离线卡片工具 `gizlet-card` |
| [gizlet/.github](https://github.com/gizlet/.github) | 共享工作流：`store-channels.yml`（GitHub dev/stable 发布）、`hosted-build.yml`（hosted CI）、`version` action |
| [gizlet/rayui](https://github.com/gizlet/rayui)、[gizlet/game-kit](https://github.com/gizlet/game-kit)、[gizlet/device-input](https://github.com/gizlet/device-input) | Rust+raylib 控件/字体/音频；游戏宿主、图形接口与 `.gzla` 离线资源打包；统一输入（Rust crate + C ABI、Web `/sdk/input/1.js`、Flutter `gizlet_device_input`） |
| [gizlet/flutter_gizlet](https://github.com/gizlet/flutter_gizlet)、[gizlet/flutter-pi](https://github.com/gizlet/flutter-pi) | 用 flutter-pi 打包 Flutter 应用（DRM/KMS、GStreamer、`GizletMediaSession`） |
| [gizlet/overeaten](https://github.com/gizlet/overeaten)、[li3g/little-prince](https://github.com/li3g/little-prince) | Rust + raylib 3D 参考：全渠道发布与构建集成、3D 与画质设置 |
| [gizlet/lights-on](https://github.com/gizlet/lights-on)、[gizlet/rayui-gallery](https://github.com/gizlet/rayui-gallery)、[gizlet/models-viewer](https://github.com/gizlet/models-viewer)、[gizlet/bud-office](https://github.com/gizlet/bud-office) | 轻量游戏、rayui 组件样例、3D 模型查看应用、局域网面板应用 |
| [gizlet/live](https://github.com/gizlet/live)、[gizlet/tailscale](https://github.com/gizlet/tailscale) | Flutter 媒体应用（焦点导航、手柄输入、后台音频、CI 与发布）；带独立设置程序的后台服务示例 |
| [gizlet/browser](https://github.com/gizlet/browser)、[gizlet/shelf-launcher](https://github.com/gizlet/shelf-launcher)、[gizlet/banana-linux-style-launcher](https://github.com/gizlet/banana-linux-style-launcher) | WPE WebKit 掌机浏览器；使用主机 API 的自定义主屏与官方主屏示例 |
| [gizlet/supertux](https://github.com/gizlet/supertux)、[gizlet/otg-device](https://github.com/gizlet/otg-device) | 带原生 rootfs 的 C++ 移植、开源 USB 配件固件 |

## 官方文章

### Agent 与开发参考

- [Gizlet skill：AI Agent 开发指南](https://gizlet.io/blog/skill-for-agents)（2026-12-20）：完整流程总览
- [仓库地图](https://gizlet.io/blog/agent-repo-map)（2026-12-20）：各仓库职责、构建到商店的链路与共享运行时
- [gizlet.toml 与 manifest 字段参考](https://gizlet.io/blog/agent-gizlet-toml)（2026-12-20）：Schema 1–5、`[[assets]]` 资源槽与包校验
- [运行时契约](https://gizlet.io/blog/agent-runtime)（2026-12-20）：应用/服务环境变量、runner、FN 菜单、后台音频、权限、电源租约、AI 网关与 Web 沙箱
- [选择技术栈与示例](https://gizlet.io/blog/choose-a-stack)（2026-12-20）：Rust + raylib、Flutter、移植与 runner
- [从本机发布](https://gizlet.io/blog/agent-local-publish)（2026-12-20）：`gizlet-publish.py`、资源包、stable 切换、回滚与镜像
- [Gizlet user API 参考](https://gizlet.io/blog/agent-user-api)（2026-12-20）：Store/账号 API、API key scope、AI 接口与上传步骤
- [不使用 runtime-pm 移植 PortMaster 游戏](https://gizlet.io/blog/agent-portmaster-migration)（2026-12-20）：原生 launcher、直接引擎 runner 与本地数据
- [Rust + raylib 掌机性能参考](https://gizlet.io/blog/agent-raylib-performance)（2026-12-19）：Mali-G31/Panfrost 性能预算、raylib 陷阱与优化

### 发布、用户指南与更新日志

- [发布到 Gizlet Store](https://gizlet.io/blog/publish-to-store)（2026-12-20）：网页/桌面 Launcher 发布、dev 与 stable 通道及回滚
- [Gizlet OS 架构](https://gizlet.io/blog/gizlet-os-architecture)（2026-12-13）：掌机系统三层结构、屏幕交接与后台音频
- [第一个 Gizlet](https://gizlet.io/blog/your-first-gizlet-in-one-sentence)（2026-12-08）：给 AI 编码助手的入门提示
- [为复古掌机设计游戏与应用](https://gizlet.io/blog/handheld-game-design)（2026-12-13）：短循环、可读 UI 与 Store 卡片美术
- [自定义主屏](https://gizlet.io/blog/custom-launchers)（2026-12-19）：用户操作指南与官方主屏；开发者权限列表见 skill `references/custom-launchers.md`
- [导出诊断日志](https://gizlet.io/blog/diagnostic-logs)（2026-12-27）：用 Gizlet Desktop 导出脱敏 `.zip` 诊断包
- [Gizlet OS Releases](https://gizlet.io/blog/gizlet-os-changelog)（2026-12-25，官方最新稳定版 v0.35.1）与 [Gizlet Store Releases](https://gizlet.io/blog/gizlet-store-changelog)（2026-12-19）

## 开发流程要点

1. **确定项目与目标**
   - 已有项目：先确认 Git 根目录和 `gizlet.toml`，复用现有检出；检查/升级先运行 `check-project.py` 并汇报使用的 skill 提交，除非产品变化否则跳过设计访谈。
   - 新项目或重设计：按 `references/decision-tree.md` 每次最多问三个会改变设计的问题（给谁、玩家每局要做什么决定或应用离线完成什么任务）；用户未决定时给出 2–3 个方向并推荐一个，说明假设，创作原创角色、美术与关卡。
   - 写一段一分钟可读的目标说明：做什么、给谁和何时用、第一版范围与不做内容、目标设备与技术栈、操作方式、桌面/CI/商店如何验证、哪些必须真机验证、发布位置和全部假设。**在得到明确同意前不要创建仓库、编码或发布**；目标变化要重新确认，确认后的目标记入项目 `README.md` 或 `AGENTS.md`。
   - 新仓库：在独立目录的 `main` 上做首个提交，包含可运行骨架、`README.md`、`AGENTS.md`、`gizlet.toml`、`.gitignore`（忽略 `dist/` 等构建产物）和用户选择的 `LICENSE`；许可证未定先询问用户。结构参考 `references/project-setup.md`。

2. **选择技术栈并搭建**
   - 官方推荐：2D 游戏、轻量 3D 游戏和手柄优先界面用 Rust + raylib（菜单/设置可用 rayui）；Flutter 应用或媒体播放器用 Flutter + `flutter_gizlet`（`entry = "flutter-pi"`，省略 `runner`）；JavaScript/TypeScript 用 `runner = "github.com/gizlet/runtime-bunjs"`；已有游戏用原生 AArch64 launcher 或直接引擎 runner 移植；纯 Rust 自绘渲染器可用 `game-kit`。详见 `references/development.md`、`references/runtimes.md`、`references/porting.md`。
   - 本工作区游戏与应用使用 C++23 + raylib 6 SDK（通过官方 `device-input` 读取输入），与官方 Rust/Flutter 推荐并行，遵守同样的 `scripts/dev.sh`、清单与发布规则。
   - 项目提供 `./scripts/dev.sh run`（`kind = "runtime"` 省略）、`build`、`test`、`package [TARGET...]`；`.gzl` 输出到 `dist/`，版本取自 `gizlet.toml` 的 `version`，打包脚本不得自行计算或追加版本后缀。仅能在掌机运行的 `run` 应报错并说明替代验证方式。
   - 输入统一通过 `gizlet/device-input`，不要自建键位表或复制其代码；读取 `GIZLET_INPUT_CONFIG`（桌面）、`GIZLET_SWAP_AB`（掌机）与默认键位。Escape、Tab、F1–F12 和修饰键为系统/浏览器保留键。网页播放时用 `guest().poll()`，不直接读 DOM 键盘事件。
   - 遵守 `GIZLET_LANG`、`GIZLET_SAVE_DIR`、`GIZLET_SHARED_DIR`，资源路径从 `GIZLET_APP_DIR` 读取，不硬编码 `/data` 或 `/media/tf1`。以非 root 用户和只读应用目录为前提设计。
   - 按实际屏幕布局：至少检查 640×480、1024×768、非 4:3（如 720×720）以及可调整大小的桌面窗口；不要假定固定分辨率。

3. **包类型与入口**

   | 类型 | 声明要点 |
   | --- | --- |
   | 原生掌机应用 | `kind = "app"`，`entry` 为 AArch64 ELF，省略 `runner`；额外依赖（如 `runtime-java` 仅支持层）列入 `runtimes` |
   | runner 应用 | `kind = "app"`，`runner` 指向有 `entry` 的 ready runtime，`entry` 为脚本/游戏内容/ROM 等输入路径；额外依赖列入 `runtimes`；只有含 `runner` 才能写 `args`（最多 32 个、每个 ≤1024 字符）与 `payload`（SquashFS） |
   | 服务 | `kind = "service"`，每个包提供全屏 `settings` 程序；只能声明网络 `capabilities`（`CAP_NET_ADMIN`、`CAP_NET_BIND_SERVICE`、`CAP_NET_RAW`），不能写 `rootfs`、`runner`、`runtimes`、`background`、`permissions` |
   | 运行时 | `kind = "runtime"`，Schema 3、SquashFS `rootfs`，无 `[[assets]]`；可运行 runner 需要 `entry`，仅挂载依赖可省略并提供 `mount_names` |
   | 后台音频 | `kind = "app"` 声明 `background = ["audio"]`，同步到每个 manifest 并实现媒体会话（`gizlet_app.h`、`rayui::media` 或 `GizletMediaSession`） |
   | 自定义主屏 | `category = "app"`、`subcategories = ["launcher"]`，至少声明 `apps.read` 或 `apps.launch`（通常两者都要）及实际使用的 `permissions`；用 `GIZLET_HOST_SOCK` 的主机代理；用 `gizlet host mock --socket PATH` 和 `launcher-sample` 测试 |
   | 掌机 Store 安装器 | `kind = "app"`、`category = "app"`、`platform = "native"`、`subcategories = ["installer"]`，通常权限为 `["apps.read", "apps.launch", "assets.scan", "store.install"]` |

   - `manifest.json` 中的 `permissions`、`background` 必须与 `gizlet.toml` 完全一致；`permissions` 只能由 `kind = "app"` 声明且每个权限只写一次。安装不授予权限，各 profile 分别授权；首次设为主屏只自动启用已声明的核心权限（`apps.read`、`apps.launch`、`status.read`、`system.open`、`device.control`），敏感权限默认关闭。
   - `platform` 仅用于 `kind = "app"`：`native`（默认，自包含应用/游戏）、`port`（游戏数据经 `[[assets]]` 单独提供）、旧 `portmaster`（仅现有 `runtime-pm` 包）、或模拟器平台（`nes`、`snes`、`gb`、`gba`、`pce`、`wswan`、`psp`、`dc`、`naomi`、`atomiswave`）。

4. **交付物**

   | 目标/项目 | 交付内容 |
   | --- | --- |
   | 掌机 | 必需：`aarch64-unknown-linux-gnu`、`tier = "lite"`；未指定型号时同一包覆盖所有受支持掌机（列表见 <https://gizlet.io/install>）；按实际屏幕布局并做真机测试（按键、屏幕、声音、存档、恢复与退出） |
   | 浏览器 | 能在浏览器运行的应用应提供 `wasm32-unknown-emscripten`、`tier = "full"`、`entry = "index.html"`；`./scripts/dev.sh web` 输出 `dist/web/index.html`，`test-web` 同时验证独立页面与无 `allow-same-origin` 的沙箱播放器；无法运行、是 Store 安装器或依赖共享 `runner` 时在 README 说明原因 |
   | Windows / macOS | 可选的原生 `full` `.gzl` 与独立安装包；仅在需要桌面 Launcher 原生安装或独立下载时添加，不添加无需说明 |
   | 服务 / 运行时 | 只交付 Gizlet OS 包；`runtime` 不需要 Web 包或桌面安装包 |

   - 清单结构：
     - `manifest.json` 的 `schema` 按包选择：1（基础 app）、2（显式 kind 无依赖/资源槽）、3（runtime、platform/runner 包、无资源槽）、4（全部引用槽使用 Schema 4 默认值）、5（任一引用槽使用 `kind = "file"`、`download = false`、`required = false`、`title`/`titles` 或 `detect`）。`schema` 只写在 `manifest.json`，不写在 `gizlet.toml`。
     - manifest 不写项目/商店字段：`hosted`、`subcategories`、`tags`、`cover`、`pattern`、`screenshots`、`about`、`links`、`controls`、`license`、`publish`、`web_play`；`icon` 指向包内副本。
     - `.gzl` 命名 `<id>-<release-version>-<target>-<tier>.gzl`，根含 `manifest.json` 与 `CHECKSUMS`（每行 `<sha256-hex>  <path>`，LF 结尾）；ZIP 仅允许 stored/deflated，拒绝符号链接、设备、setuid、加密与 ZIP64。
     - 限制：`gizlet.toml`/`manifest.json` ≤64 KiB；路径相对、`/` 分隔、≤200 字符、无 `.`/`..`/空段；单个 `.gzl` 或 `.gzla` ≤2 GiB；包加挂载资源 ≤4 GiB 解压且 ≤20,000 条目；Web 包加挂载资源压缩与解压均 ≤512 MiB。
   - 资源槽（`[[assets]]`，仅 `kind = "app"`/`service`，最多 8 个，每个槽必须被至少一个 `[[packages]].assets` 引用）：
     - 多平台共享资源（Schema 4 默认：`kind = "dir"`、`download = true`、`required = true`）：`gizlet-publish.py pack-assets` 生成 `<id>-assets-<name>.gzla`，含根 `asset.json`（Schema 1，无版本/平台字段）与 `CHECKSUMS`；`--source NAME=DIR` 可指定源目录或根挂载。
     - 可选托管 DLC（Schema 5：`required = false`，可带 `title`/`titles`）：默认不下载，玩家在 Launcher 中按需安装/卸载。
     - 玩家本地数据（Schema 5：`download = false`，`kind = "dir"` 或 `"file"`，可配 `[[assets.detect]]`）：绝不打包或上传，也不生成 `.gzla`，manifest 中省略 `size`/`sha256`；`kind = "file"` 必须 `download = false`。发布前用 `gizlet-publish.py test-detect SCAN_PATH [--slot NAME] [--json]` 或 `check-project.py --test-detect SCAN_PATH` 对真实目录/文件/`.zip` 样本验证，每个测试槽至少匹配一次。
     - 含必需本地槽（`download = false` 且 `required = true`）的应用会禁用 Web 播放并在商店页显示“Local game data required”提示；同应用原生与 Web 包共享 `download = true` 资源时，Web 端应在运行时获取文件，避免把 Emscripten `--preload-file` 数据写进包。
     - 运行时读取 `GIZLET_ASSETS_JSON` 或 `GIZLET_ASSET_<NAME>_PATH`（槽名大写、非字母数字转 `_`），必需槽必须可用，可选槽可缺失。

5. **商店页与检查**（应用含 runner 游戏；服务可省略封面、截图、控制说明与 about 页；隐藏的 runtime 可省略图标）

   - `description` 一至两句、≤500 字符，先写体验；提供 `zh-CN` 的 `descriptions` 及其他 UI 支持语言；名称有翻译时提供 `names`。
   - 美术：至少 512×512 全出血正方形 `icon`（Store 接受 256×256，但 `check-project.py` 在低于 512×512 时警告；不画圆角、内边距或阴影，64×64 仍可辨认）；16:9 `cover` 至少 1280×720（推荐 1920×1080），全出血主体居中，不能是截图或图标加纯色底；3–8 张同一 UI 语言、当前版本、无调试浮层的真实 4:3 `screenshots`（1024×768 或更大，如 1280×960）；`color` 为 `#RRGGBB`；可选 `pattern` 为 512×512 无缝透明 PNG/WebP 瓦片。
   - `controls` 与实际绑定及 README 一致（按钮取 `dpad`、`a`、`b`、`x`、`y`、`l`、`r`、`start`、`select`，最多 12 项，每个动作提供 `zh-CN` `actions`）；`about` 提供英文与 `zh-CN` Markdown；`license` 用 SPDX 表达式（如 `MIT`）。
   - `subcategories` 使用官方小写 ID：`game` 为 `action`、`adventure`、`arcade`、`puzzle`、`platformer`、`rpg`、`racing`、`shooter`、`strategy`、`sports`、`simulation`、`casual`、`emulator`；`app` 为 `media`、`reading`、`productivity`、`learning`、`utility`、`developer`、`launcher`、`installer`；`service` 为 `network`、`sync`、`server`。旧 `tags` 迁移到标准 ID 后移除。
   - 其他字段：`publish = false` 从 Explore/Store 搜索/精选/开发者页隐藏，但保留直接页面、链接安装与更新；`links` 为可选 HTTPS URL（除 `website`、`mastodon` 外需匹配服务域名）；`web_play = true` 仅用于无 Web 包、用 GitHub Pages 提供在线玩的公开应用。
   - 美术源文件、SVG、生成/截图脚本放 `store/`，来源与许可证记入 `ASSETS.md`，每张图按实际尺寸人工检查（图标 64×64 与 512×512，封面 640×360 与原图，截图原尺寸）。
   - 打包后用 Python 3.11+ 运行 `python3 "$SKILL_DIR/skills/gizlet-dev/scripts/check-project.py" .`，同时在 `gizlet.toml` 与 `dist/*.gzl` manifest 中修复 error；warning 需有明确依据。项目含 `[[assets.detect]]` 时追加 `--test-detect SCAN_PATH`。规则见 `references/store-listing.md`、`references/desktop-packages.md`。

6. **发布**

   - 路线：每个 Gizlet `id` 只能有一条路线。顶层 `hosted = "gizlet.io/<owner>/<slug>"` 为本机 hosted；workflow 调用 `store-channels.yml@latest` 为 GitHub Releases；两者同时存在由 `check-project.py` 报错，需先与用户解决；两者都没有时只问一次并记录到 `README.md` 或 `AGENTS.md`，本工作区默认 hosted。用户没有 GitHub 账号或 `bash scripts/github-ready.sh` 未通过时推荐 hosted。路线和 `id` 注册后不可切换。
   - 本机 hosted：`gizlet-publish.py login` 只走浏览器授权（让用户在浏览器核对代码并点击 Allow，绝不索要密码）；token 保存在 `~/.config/gizlet/publish.json`（0600，90 天不活动过期；`logout` 遗忘；CI 用 `GIZLET_API_KEY` publish scope，优先于本地 token）。首次 `create SLUG`（slug 为 1–100 个 ASCII 字母、数字、`.`、`-`、`_`，不能仅为 `.`/`..`，存为小写；账号默认最多 20 个 hosted；`id` 唯一永久）写入 `hosted` 行并提交；相关命令还支持 `--project DIR`、`--repo KEY`。
   - 上传前准备：`pack-assets` 生成可下载 `.gzla`；`test-detect` 验证本地检测规则；`./scripts/dev.sh test` 与 `package` 生成全部声明的 `.gzl` 到 `dist/`；运行 `check-project.py` 达 0 error。`status` 先核对目标、构建号与可复用资源；`upload` 读取 `dist/`（`--dist DIR` 可改）中每个同 id/target/tier 最近修改的 `.gzl`，等待 Store 校验最长 10 分钟，预留构建号并把 `<version>-dev.N` 与 Schema 4/5 资源元数据零拷贝写入包内 `manifest.json` 与 `CHECKSUMS`。每个 gizlet 每 24 小时最多 50 次构建。`--reuse-assets` / `--reuse-art` 会复用最近 ready 构建中匹配的资源包或美术；缺失文件即使不加参数也可能被复用，改动资源时必须提供新文件并去掉对应复用参数。中断或超时后用 `status` 查看 tag 与错误，`failed` 修复后重新打包上传。
   - 正式发布：`stable --tag vX.Y.Z-dev.N`（或 `--build N`）仅把 `stable` 指向已 `ready` 且 `promotable` 的构建，不改 tag、包字节与构建号；仅在用户明确要求稳定版时执行。未指定参数时选择带 `latest` role 的 ready 构建或第一个 promotable 构建，可能是之前的 stable，因此应指定已测试的 tag。切换时若使用了不同的 `.gzla`，Store 可立即回收旧资源包并清空 `previous_stable_tag`，导致无法回滚；仅代码更新且资源相同时保留回滚。回滚前先 `status` 确认旧构建仍 `ready`/`promotable`；旧文件已被清理时重新构建并上传旧版本的新构建，验证后再切换。
   - 镜像：脚本首次尝试 gizlet.io，失败时按 `sites.gizlet.io` TXT/DoH 选择官方镜像，也可用 `GIZLET_SITE` 指定；浏览器授权、上传与链接使用该镜像域名，但 Store key 始终是 `gizlet.io/...`，token 跨镜像有效。
   - 绑定 GitHub 自动上传（hosted 可选）：在发布控制台（Account → Gizlets 或桌面 Launcher 的 Developer → My Gizlets）由用户绑定仓库（需 admin/maintain；私有仓库需 Gizlet GitHub App；已被 GitHub gizlet 使用的仓库不能绑定；Agent token 绑定返回 `403 browser_required`）。随后按 `assets/hosted-ci.yml` 添加 `.github/workflows/hosted-ci.yml`，调用共享 `hosted-build.yml`；默认分支推送上传 dev 构建，PR 只构建测试；OIDC 不能切换 `stable`，仍需本机 `stable` 或控制台。
   - GitHub Releases：先 `bash scripts/github-ready.sh` 检查 gh 与 `workflow` scope；按 `assets/store-ci.yml` 添加 `.github/workflows/store-ci.yml` 调用 `store-channels.yml@latest`；每个打包 job 在 checkout 后立即用 `gizlet/.github/.github/actions/version@latest`，保留 `concurrency` 且 `push` 不加路径过滤；release job 需要 `contents: write` 与 `id-token: write`；推 `main` 发布 `<version>-dev.<run>`，在 `main` 历史提交打 `v<version>` tag 发布正式版，之后提升 `version`。不写 `hosted`；仓库 Website URL 指向 `https://gizlet.io/github.com/<owner>/<repo>`（小写规范域）；私有仓库需 Gizlet GitHub App 授权。GitHub 路线也支持本机直接上传（需关联的 admin/maintain）。
   - 发布后按 [release.md](release.md) 第 5 节核对 `status`、release API 与每个 target/tier、dev/stable 的 `/install`（带 `split=2`），区分 `listed`/`published`/`unpublished`/`blocked` 可见性与“链接可安装 / 审核通过 / 已进入掌机商店下载安装运行”。有 Web 包时测试并给出 `https://gizlet.io/play/gizlet.io/<owner>/<slug>` 链接。

7. **如实汇报**：说明在桌面、CI、Store 实际验证了什么；实体按键、屏幕可读性、声音、存档与退出仍需真机验证，未执行的项明确标注，不声称未执行的设备测试。

本工作区后续游戏和应用的发布默认采用本机 hosted 路线，完整交付物、验收门槛与发布后核对见 [发布流程与约束](release.md)。

## 运行环境约定

- 应用和服务以各自非 root UID/GID（20000–59999）运行，不假定存在 passwd 条目；应用有 `NoNewPrivileges`、umask `007`、无内核能力，包目录只读。不要硬编码 `/data` 或 `/media/tf1`，路径从环境变量读取。
- 主要环境变量：

  | 变量 | 含义 |
  | --- | --- |
  | `GIZLET_APP_ID` / `GIZLET_APP_DIR` | 反向域名包 ID；只读包目录（兼初始 `cwd`） |
  | `GIZLET_SAVE_DIR` | 当前 profile 的私有数据目录（`0700`），存盘、设置、凭据、数据库，更新/卸载仍保留 |
  | `GIZLET_SHARED_DIR` | 同应用跨 profile 的公共文件目录；读写权限较宽，缺失或为空时回退到 `GIZLET_SAVE_DIR` |
  | `XDG_CACHE_HOME` | 可替换缓存，跨 profile 共享 |
  | `GIZLET_LANG` / `GIZLET_SWAP_AB` | profile 语言（掌机为 `en` 或 `zh-CN`）；是否交换 A/B |
  | `GIZLET_INPUT_CONFIG` | 桌面 Launcher 提供的 `input.json`（version 1）路径，存在时决定 A/B 映射 |
  | `GIZLET_RUNTIME_1` | Runtime 1 目录；`GIZLET_FONT_DIR` 含 `GizletSans-Regular.ttf`、`GizletSans-Bold.ttf` 与 `phosphor-icons.json` |
  | `GIZLET_ROOTFS` | 应用可选 `rootfs` 的只读挂载（`ro,nodev,nosuid`） |
  | `GIZLET_BROKER` / `GIZLET_UINPUT_SOCK` | 以应用身份请求受允许的 `gizlet` 命令的 socket；应用专属虚拟输入代理（`/dev/uinput` 保留给 OS） |
  | `GIZLET_HOST_SOCK` | 自定义主屏/权限应用的主机代理 socket（JSON lines，含 `hello` 的 `capabilities` 与 `profile`） |
  | `GIZLET_PAYLOAD_ROOT` / `GIZLET_RUNNER_ROOT` / `GIZLET_RUNTIMES_JSON` | runner 应用挂载的 payload、runner 的 rootfs、已挂载 runtime 数组（含 `id`、`mount_names`、`path`） |
  | `GIZLET_ASSETS_JSON` / `GIZLET_ASSET_<NAME>_PATH` | 资源槽解析结果与各槽路径 |
  | `GIZLET_SERVICE_ID` / `GIZLET_SERVICE_DIR` / `GIZLET_STATE_DIR` / `GIZLET_RUNTIME_DIR` | 服务 ID、只读包目录、私有持久状态目录（也是 `HOME`）、每次启动清空的运行时目录（放 socket/PID/锁） |

- Runtime 1：动态链接入口通过 `$GIZLET_RUNTIME_1/bin/gizlet-run` 启动，优先搜索 runtime 的 `lib/`。raylib 6.0 对应 `libraylib.so.600`，6.2 对应 `libraylib.so.620`；用 `gizlet-vk-info` 检查 Vulkan（Lavapipe/llvmpipe 为软件渲染）。
- Runner 合约：`<runner.entry> run --dir=<app_or_payload_dir> --entry=<app.entry> --save=<save_dir> [-- <args...>]`；`--dir` 在挂载 payload 时为 `GIZLET_PAYLOAD_ROOT`，否则为 `GIZLET_APP_DIR`，工作目录保持 `GIZLET_APP_DIR`。共享 runtime 安装在 `/var/lib/gizlet/device/packages/runtimes/<id>/`，每设备一次；`entry` 必须位于 `.gzl`、必需的可托管/本地资源槽或 `payload` 中。
- 生命周期：`[[FN]]` 打开系统菜单（内核 overlay/OSD 平面）；`focus off` 时暂停游戏与输入，`focus on` 恢复；退出时 `gizlet run` 先发 `SIGTERM`，3 秒后仍运行才发 `SIGKILL`，应及时保存。`SELECT` / `START` 归应用所有，退出由 `FN` 处理。后台音频 `background = ["audio"]` 只允许一个应用，暂停/停止 10 分钟后结束，Kids 模式禁用。
- 服务：systemd 通过 `gizlet service exec <id>` 切换 UID 启动主进程；无显示、无附加组、无 `GIZLET_BROKER`。主进程保持前台，退出码 0 为正常停止；崩溃 2 秒后重启，每分钟最多 5 次；停止/更新/卸载对进程组发 `SIGTERM`，15 秒后 `SIGKILL`。日志用 `gizlet service logs ID`；设置界面由 `gizlet service settings ID` 启动，只可控制自身服务；新服务安装后立即并随启动运行，缺少必需的本地资源时保持安装但停止，替换版本在 3 秒启动检查内失败会回退旧版本。
- 权限与主机代理：只有 `kind = "app"` 声明 `permissions`，安装不授予任何权限，各 profile 分别授权，新版本新增权限默认关闭；Kids 模式禁止 `fs.external`、`saves.manage`、`packages.manage`、`assets.scan`、`store.install`。恢复/清空存档、安装本地包、卸载应用与 `store.install` 会弹出屏幕按键确认条，答错会锁定该应用至重启。`GIZLET_HOST_SOCK` 协议方法、事件与错误码见 `references/custom-launchers.md`；也可用 `gizlet host COMMAND --json`，拒绝时退出码 77。桌面上用 `gizlet host mock --socket PATH [--mode launcher|preview|app] [--grant all|LIST] [--kids] [--decline]` 测试。
- 电源租约（`/run/gizlet/power.sock`）：按行发送 `awake`、`screen off`、`screen on`、`release`、`sleep`，关闭连接释放；电量 ≤3% 且未外接电源时 `gizlet-power` 发送 `battery-low` 并撤销全部租约。
- 打印：`gizlet print submit FILE.pdf --wait --json`（PDF ≤64 MiB，默认使用 profile 的 IPP Everywhere/AirPrint 打印机），另有 `status JOB`、`cancel JOB`、`printers`。
- 本地 AI 网关：`http://127.0.0.1:8766/v1`，默认关闭，启用后转发到登录账号关联的 OpenRouter；OpenAI SDK 设 `baseURL` 为该地址并传非空占位 `apiKey`；要求 `Host: 127.0.0.1:8766`，带 `Origin` 或非 `none` 的 `Sec-Fetch-Site` 返回 `403 forbidden_origin`；JSON ≤1 MiB、multipart 转写 ≤26 MiB；`gizlet/test` 模型返回固定免费结果。
- Web 沙箱：包文件位于 `/play/<key>/<tag>/`，iframe 无 `allow-same-origin`、无 cookie/`localStorage`/IndexedDB；仅可用相对路径与站点根 `/sdk/input/1.js`。通过 `guest().poll()` 读输入、`guest().ready` 后使用 `guest().storage` 存档、`guest().active()` 失焦暂停；文字输入用由 `poll()` 驱动的屏幕键盘。
- 共享文件与后台下载：共享内容在更新、删除 profile 和卸载后保留，用户可在卸载或存储设置中显式清除（影响所有 profile，不影响个人存档）；共享 runtime 在最后一个依赖应用卸载后仍保留，需单独卸载或 Settings → Runtimes → Clean Unused；卸载应用会撤销权限并清除各 profile 的主屏分配。迁移公共文件用 `gizlet shared migrate <相对目录> --json` 并按返回的 `import` 合并；后台下载先查 `gizlet download capabilities --json`（version 1），通过 `gizlet download submit - --json` 提交 UTF-8 JSON 清单（≤8 MiB，`file`/`bundle`/`archive`，`scope` 为 `shared` 或 `save`，`dedup_key` 等），用 `list`/`watch`/`status`/`cancel` 跟踪，`watch` 不要放在 UI 线程。

## 与本工作区的关系

本工作区专门用于 Gizlet OS 的应用与游戏开发；当前测试掌机见 [README.md](../README.md)（Gizlet OS v0.27.0，官方最新稳定版为 v0.35.1）。技术栈与流程以官方 Gizlet skill 为准，旧 R36S 系统的 C++23/SDL2/GLES 与 Ports 开发保留在独立仓库 `/home/jark006/r36s-workspace`，两个仓库互不影响。

- 真机验证：硬件 OSD 安装确认条、虚拟手柄应答与 root SSH 配合见 [device-testing.md](device-testing.md)。
- [sdk/](../sdk/README.md)：对旧 `r36s-workspace/runtime` 的移植/重实现，基于 raylib 6.0 与官方 `device-input`，提供输入、2D/3D、Gizlet Sans 字体、菜单、音频、存档和主循环。
- [apps/sdk-demo](../apps/sdk-demo/README.md)：使用 SDK 的 3D 示例应用，可复制作为新项目起点。
