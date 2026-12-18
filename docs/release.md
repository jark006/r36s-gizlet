# Gizlet Store 发布流程与约束

本文是 `r36s-gizlet` 工作区的发布约束，适用于 `games/`、`apps/` 以及需要上架的服务项目。首次上架和后续更新都必须按本文执行；官方规范若有更新，以固定提交的 `gizlet/skill` 为准，并把可复用的变化回写到本文。已完成的本机 hosted 参考实现见 [`games/scrap-storm`](../games/scrap-storm/README.md)。

## 1. 发布路线与前置确认

### 1.1 固定官方 skill 版本

发布前先解析 `git@github.com:gizlet/skill.git` 默认分支的具体提交，并从同一提交读取 `skills/gizlet-dev/SKILL.md`、`references/` 和 `scripts/`；不要在指南、模板和脚本之间混用版本。

```sh
SKILL_DIR=$(mktemp -d /tmp/gizlet-skill.XXXXXX)
git clone --depth 1 git@github.com:gizlet/skill.git "$SKILL_DIR"
git -C "$SKILL_DIR" rev-parse HEAD
```

至少阅读：

- `skills/gizlet-dev/SKILL.md`
- `skills/gizlet-dev/references/release.md`
- `skills/gizlet-dev/references/store-listing.md`
- `skills/gizlet-dev/references/release-local.md`（GitHub 路线另读 `release-github.md`）
- 本仓库 `AGENTS.md`、`docs/gizlet.md` 与目标项目的 `AGENTS.md`

### 1.2 选择且锁定一条路线

| 项目现状 | 路线 | 约束 |
| --- | --- | --- |
| `gizlet.toml` 有顶层 `hosted = "gizlet.io/<owner>/<slug>"` | 本机 hosted（本工作区默认） | 用 `gizlet-publish.py` 打包并上传；可绑定 GitHub 后加 `hosted-ci.yml` 自动上传 dev，但正式通道仍由本机 `stable` 切换 |
| `.github/workflows/` 调用 `store-ci.yml` 或 `store-channels.yml` | GitHub Releases | 推 `main` 发 dev，推 `v<version>` tag 发 stable；不得再写 `hosted` 或使用 `hosted-ci.yml` |
| 同时存在两种路线 | 配置错误 | 先与开发者确认保留哪条，再移除另一条 |
| 两种都没有 | 尚未选择 | 首次发布前只向开发者询问一次并记录；本工作区推荐本机 hosted |

- 同一个 Gizlet ID 只能绑定一条路线，注册后不可切换。
- 选定结果要落到项目 `README.md` 或 `AGENTS.md`；本机路线由 `gizlet-publish.py create <slug>` 写入 `hosted`，GitHub 路线由 CI workflow 体现。
- 不要把 `store-ci.yml` / `store-channels.yml` 与 `hosted` 或 `hosted-build.yml` 混用。
- 首次创建前与开发者确认 `id`、名称和 slug；`id` 与 hosted 键创建后永久不变。slug 使用小写，遵循 GitHub 仓库命名规则。
- 创建后检查 `git diff gizlet.toml` 并提交绑定行；记录本次使用的 `gizlet/skill` 提交，便于追溯。

## 2. 项目交付物

### 2.1 清单与商店字段

游戏和应用必须提供完整商店页；`service` 无屏幕，可省略封面、截图、`controls` 和 `about`，`runtime` 按官方隐藏条目规则处理。逐项核对以下字段：

| 项目 | 要求 |
| --- | --- |
| `id` / `name` / `version` | `id` 全局唯一；`version` 用纯 SemVer（如 `0.1.3`），不得带 `-` 或 `+` 后缀 |
| `kind` / `category` / `subcategories` | 按实际类型填写；游戏使用 `kind = "app"`、`category = "game"`，工具应用使用 `category = "app"`，`subcategories` 使用官方小写 ID |
| `description` | 一至两句、不超过 500 字符，先写体验和卖点；卡片会截断后文 |
| `descriptions` / `names` | 提供简体中文 `zh-CN`；名称有翻译时提供 `names`；其他 UI 语言同步补齐 |
| `icon` | 512×512 或更大的全出血正方形，不透明到边缘，不画圆角、内边距或阴影；64×64 仍可辨认 |
| `cover` | 16:9，至少 1280×720，推荐 1920×1080；全出血、主体居中、避免小字；不能是截图或图标加纯色底；640×360 仍可读 |
| `screenshots` | 3–8 张真实 4:3 截图，1024×768 或更大（如 1280×960）；同一 UI 语言、当前版本、无调试浮层或占位数据；核心玩法排第一 |
| `color` | `#RRGGBB`，取封面或图标主色 |
| `controls` | 覆盖实际使用的全部按键，与实际绑定及 README 一致；每个动作提供简体中文 `actions` |
| `about` | 英文与简体中文 Markdown，说明玩法、特色、技巧和制作信息；不要写构建教程 |
| `license` / 素材权利 | 使用明确许可证；不得发布无授权的 ROM、BIOS 或商业素材 |

### 2.2 包与美术交付

- 项目提供 `./scripts/dev.sh run`（服务除外）、`build`、`test`、`package [TARGET...]`；`.gzl` 输出到 `dist/`。掌机包至少声明 `aarch64-unknown-linux-gnu` / `lite`。
- 游戏和应用的 `gizlet.toml` 图标随包打入 `.gzl` 根目录（例如 `icon.png`），并写入 `manifest.json` 的 `"icon": "icon.png"`；`manifest.json` 与 `CHECKSUMS` 由打包脚本生成并校验。
- 能在浏览器运行的应用应提供 `wasm32-unknown-emscripten` / `full` 的 Web 包；不能提供时，必须在项目 `README.md` 说明原因（如依赖硬件或桌面图形库）。
- 声明 `[[assets]]` 时，按官方指南生成 `.gzla`；`download = true` 的包用 `pack-assets` 构建，声明 `[[assets.detect]]` 时用 `test-detect` 对真实样本目录或 `.zip` 验证；`download = false` 不打包上传。
- 商店素材的源文件、SVG、生成脚本和截图脚本放在 `store/`，并提供 `store/README.md` 说明每个文件的来源与复现命令。
- 原创与第三方素材的来源、作者和许可证记录在项目 `ASSETS.md`。
- 每张图都要人工按实际尺寸检查：图标看 64×64 和 512×512，封面看 640×360 和原图，每张截图看原尺寸；检查模糊、裁切、杂乱、过期、风格不一致或占位内容。
- 项目 `README.md` 写清游戏/应用说明、操作方式、构建与打包命令、Web 包例外（如有）以及发布记录。
- 字段和文案格式可参考 [`games/scrap-storm/gizlet.toml`](../games/scrap-storm/gizlet.toml)，素材组织方式可参考 [`games/scrap-storm/store/README.md`](../games/scrap-storm/store/README.md)；新项目必须自行准备对应素材和文案，不能直接照搬。

## 3. 本地验收硬门槛

上传前必须全部满足，不能以“后面再修”跳过：

- [ ] **测试**：在目标项目运行 `./scripts/dev.sh test`（或项目等价测试），通过自测、交叉编译、打包装校验。
- [ ] **打包**：运行 `./scripts/dev.sh package`，确认 `dist/*.gzl` 与 `gizlet.toml` 的 `[[packages]]` 对应，包内 `manifest.json` 与 `CHECKSUMS` 一致。
- [ ] **官方检查**：在目标项目目录运行 `python3 "$SKILL_DIR/skills/gizlet-dev/scripts/check-project.py" .`，要求 **0 error**；warning 必须有明确、非阻断的依据。例如无 Web 包但 README 已说明原因属于可接受提示；字段缺失、尺寸错误、清单不一致等 error 必须修复。
- [ ] **版本**：`gizlet.toml` 的 `version` 为纯 SemVer；已有 stable 发布后继续开发新版本时，先按语义提升基础版本（如 `0.1.3` → `0.1.4` 或更高）。
- [ ] **工作区卫生**：`git diff --check` 通过；检查 `git status` 与 `git diff`，不要提交 `build/`、`dist/`、临时 skill 检出、token、API key、`.env` 或其他敏感信息。
- [ ] **资源槽（如适用）**：`pack-assets` 生成的 `.gzla` 与声明一致；`test-detect` 对真实样本验证通过。
- [ ] **真机**：UI、输入、音频、存档、服务生命周期等按 `AGENTS.md` 在真机验证；主机测试和 `--self-test` 不能替代真机结论。

## 4. 本机 hosted 发布步骤

以下命令在目标项目目录执行；`SKILL_DIR` 指向 1.1 的固定提交检出。脚本要求 Python 3.11+，若系统 `python3` 较旧，可用 `uv run --python 3.12` 调用同一脚本。

### 4.1 登录

```sh
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" login
```

- 首次发布或命令提示 `Not signed in` 时执行；为等待用户授权预留至少 15 分钟。
- 让开发者自己在浏览器核对页面显示的代码并点击 **Allow**；绝不索要密码、验证码或 token。
- token 保存在 `~/.config/gizlet/publish.json`（权限 0600），只用于发布该账号的 Gizlet，不得提交、复制到仓库或发给他人。
- WSL 下 `xdg-open` 可能无法调起浏览器；按 `~/.codex/windows-wsl.md` 使用 Windows PowerShell 7 打开脚本打印的 URL，或让开发者手动打开。授权中断后在有效期内重新执行即可继续同一代码。

### 4.2 首次创建 hosted 条目

```sh
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" create <slug>
```

- 仅在首次发布且与开发者确认 slug 后执行一次；账号最多创建 20 个 hosted 条目。
- 命令根据 `gizlet.toml` 的 `id`、`name`、`version` 创建 `gizlet.io/<handle>/<slug>`，并写入顶层 `hosted = "gizlet.io/<handle>/<slug>"`。
- 检查写入结果后提交 `gizlet.toml`；该标识和路线之后不可更改。

如果 hosted 项目还要绑定 GitHub 自动上传 dev：由开发者在发布控制台绑定仓库（Agent 不能绑定），再按官方模板添加 `.github/workflows/hosted-ci.yml`；不得添加 `store-ci.yml` / `store-channels.yml`，`stable` 仍由本机切换。

### 4.3 打包并上传 dev 构建

```sh
./scripts/dev.sh test
./scripts/dev.sh package
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" upload
```

- `upload` 读取 `dist/` 中每个 `[[packages]]` 最新的 `.gzl`，预留构建号 `#N`，把 `manifest.json` 和 `CHECKSUMS` 中的版本零拷贝更新为 `<version>-dev.N`，上传商店素材、资源包和全部声明的 `.gzl`，并等待服务端只读校验。
- 不要手工解包修改包内版本或 `CHECKSUMS`；也不要为“正式版”重新打包。正式发布只需移动 `stable` 指针。
- 声明了可下载 `[[assets]]` 时，先运行 `pack-assets`；只改代码且 `.gzla` 未变时可给 `upload` 加 `--reuse-assets`。缺少本地素材或传 `--reuse-art` 时会复用最近一个 ready 构建的素材。
- 上传成功后记录输出中的构建号、tag 和平台列表。

### 4.4 切换正式通道

```sh
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" stable --tag vX.Y.Z-dev.N
```

- 仅在用户明确要求“发布稳定版/正式版/上架”时执行；首次发布也要等用户确认或按其明确指令切到 stable。
- 本机 hosted 的 `stable` 是移动 `stable_tag` 指针，目标仍是已 `ready` 的 `vX.Y.Z-dev.N`，不会新建 `vX.Y.Z` tag 或重新打包。也可用 `--build N` 指定构建。
- 回滚用旧的 `ready` tag 或 build：`stable --tag <旧tag>` / `stable --build <N>`；`previous_stable_tag` 可在 `status` 中查看。
- 上传失败时不要改远端包；修复源码、重新 `dev.sh test` 和 `package`，再 `upload` 生成新构建。

### 4.5 GitHub Releases 路线（仅在开发者明确选择时）

1. 按固定提交的 `references/release-github.md` 检查 GitHub CLI 登录与 `workflow` scope，并确认仓库 Website URL 指向对应的规范 gizlet.io 分享页。
2. 添加 `.github/workflows/store-ci.yml`（调用共享的 `store-channels.yml`）；不要在 `gizlet.toml` 写 `hosted`，也不要添加 `hosted-ci.yml`。
3. 推 `main` 自动发布 `<version>-dev.<run>` 到 dev；在 `main` 的历史提交上推 `v<version>` tag 发布 stable。正式发布后按语义提升 `gizlet.toml` 的 `version`。
4. 使用 `https://gizlet.io/api/v1/gizlets/github.com/<owner>/<repo>/...` 验证；商店素材、本地验收和真机要求与本机路线相同。

## 5. 发布后验证与记录

上传或切换 `stable` 后，不能只看脚本成功退出；必须完成以下核对。

### 5.1 状态与 API

```sh
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" status
curl -fsS 'https://gizlet.io/api/v1/gizlets/gizlet.io/<owner>/<slug>/releases/<tag>'
curl -fsS 'https://gizlet.io/api/v1/gizlets/gizlet.io/<owner>/<slug>/install?target=aarch64-unknown-linux-gnu&tier=lite&channel=dev'
curl -fsS 'https://gizlet.io/api/v1/gizlets/gizlet.io/<owner>/<slug>/install?target=aarch64-unknown-linux-gnu&tier=lite'
```

- `status` 确认 `stable_tag`、`previous_stable_tag`、dev、构建号、绑定仓库和可见性（`listed` / `unlisted`）。
- Release 响应必须为目标 tag 的 `ready` 状态。
- `/install` 必须覆盖项目声明的每个 `target` / `tier`（含 Web 包），以及 dev 和 stable 两个通道；核对版本号、tag、包 URL、`runtimes[]` 等字段。
- 使用镜像时，分享链接可能显示镜像域名，但 Gizlet 键和 API 仍使用规范的 `gizlet.io/...`；验证时以规范域名和 `status`/脚本输出为准。
- 发布失败或中断时，先查 `status` 和各构建错误，再决定重传或重跑；不要手工伪造构建状态。

### 5.2 分享页与商店素材

- 打开 `https://gizlet.io/<owner>/<slug>`（或脚本输出的短链），检查名称、中文描述、封面、图标、截图、`about` 和 `controls` 均正确且资源可访问。
- 用简体中文环境检查（如 `Accept-Language: zh-CN`）确认中文名称和描述生效。
- 有 Web 包时，打开 `https://gizlet.io/play/gizlet.io/<owner>/<slug>` 验证可玩性。
- 区分三件事：**链接可安装**、**审核通过**、**已进入掌机 Store 列表并成功下载安装运行**。没有实际验证前不得写后两项。

### 5.3 真机验证

- UI、输入、音频、存档、服务生命周期及商店安装行为必须按 `AGENTS.md` 的真机环境约定验证；主机测试和 `--self-test` 不能替代真机结论。
- 先通过 RemoteOps 做只读检查；需要 Launcher/DRM 或 `gizlet install/start` 时按 `AGENTS.md` 使用 root SSH。服务以非 root 用户运行，状态只写入 `$GIZLET_STATE_DIR` / `$GIZLET_SAVE_DIR`。
- 记录实际执行的设备、系统版本、场景和结果；未执行的项标为待确认。

### 5.4 写入项目 README

每个项目在 `README.md` 中维护“发布”和“验收记录”，至少包括：

- Gizlet ID、发布路线、`hosted` 标识、分享/安装页链接。
- 本次构建号、`tag`、是否已切 `stable`、可见性、审核状态。
- 主机测试、官方 `check-project.py`、HTTP 安装 API、素材人工检查结果。
- 真机结果（含商店下载/安装/运行）；未确认项明确写“待确认”，不要把“链接可安装”写成“已上架”。

`games/scrap-storm` 的记录可作为格式参考：本机 hosted、`gizlet.io/jark006/scrap-storm`、构建 `#1`（`v0.1.3-dev.1`）、已切 stable、商店审核通过并已在掌机通过商店下载安装运行。

## 6. 更新、回滚与提交

- 更新顺序：修改代码/素材 → 按语义提升 `gizlet.toml` 基础版本（已发布 stable 后继续开发新版本时必须提升）→ `./scripts/dev.sh test` → `./scripts/dev.sh package` → `upload` → 验证 → 用户要求时 `stable`。
- 回滚只移动 `stable` 指针到旧 ready tag/build；不要重新上传或修改已发布字节。回滚后修改源码需重新验证并上传新构建。
- 提交前：`git diff --check`、检查 `git status`；只提交应版本化的文件：源码、`gizlet.toml`、`store/` 源素材与生成脚本、`ASSETS.md`、`store/README.md`、项目 README 发布记录和 `docs/`。不要提交 `build/`、`dist/`、临时 skill 检出、token 或 API key。
- 提交说明用简洁中文，聚焦本次发布内容；除非用户明确要求，不要 commit 或 push。推送后若使用 GitHub Releases 路线或绑定了 `hosted-ci.yml`，检查对应 workflow 是否针对正确提交运行。
