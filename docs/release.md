# Gizlet Store 发布流程与约束

本文是 `r36s-gizlet` 工作区的发布约束，适用于 `games/`、`apps/` 以及需要上架的服务项目。首次上架和后续更新都必须按本文执行；官方规范若有更新，以固定提交的 `gizlet/skill` 为准，并把可复用的变化回写到本文。本文最近按 2026-12-29 官网资料核对（官网文章更新至 2026-12-27，`gizlet/skill` 提交 `662b75076cebcbc89ce2a69692c6822e8fbb6a76`）。已完成的本机 hosted 参考实现见 [`games/scrap-storm`](../games/scrap-storm/README.md)。

## 1. 发布路线与前置确认

### 1.1 固定官方 skill 版本

发布前先解析 `git@github.com:gizlet/skill.git` 默认分支的具体提交，并从同一提交读取 `skills/gizlet-dev/SKILL.md`、`references/`、`scripts/` 和 `assets/`；不要在指南、模板和脚本之间混用版本。

```sh
SKILL_DIR=$(mktemp -d /tmp/gizlet-skill.XXXXXX)
git clone --depth 1 git@github.com:gizlet/skill.git "$SKILL_DIR"
SKILL_COMMIT=$(git -C "$SKILL_DIR" rev-parse HEAD)
echo "$SKILL_COMMIT"
```

至少阅读：

- `skills/gizlet-dev/SKILL.md`
- `skills/gizlet-dev/references/release.md`
- `skills/gizlet-dev/references/store-listing.md`
- `skills/gizlet-dev/references/release-local.md`（GitHub 路线另读 `release-github.md`）
- `skills/gizlet-dev/references/desktop-packages.md`（平台包、Schema 4/5 与 `[[assets]]` 资源槽）
- `skills/gizlet-dev/references/distribution.md`（Web 包）
- 涉及权限、主页或 Store 安装器时读 `skills/gizlet-dev/references/custom-launchers.md`
- 涉及 runner / 移植 / 升级时读 `runtimes.md`、`porting.md`、`migration.md`
- 本仓库 `AGENTS.md`、`docs/gizlet.md` 与目标项目的 `AGENTS.md`

把本次使用的 `SKILL_COMMIT` 记入发布记录或项目 README。

### 1.2 选择且锁定一条路线

| 项目现状 | 路线 | 约束 |
| --- | --- | --- |
| `gizlet.toml` 有顶层 `hosted = "gizlet.io/<owner>/<slug>"` | 本机 hosted（本工作区默认） | 用 `gizlet-publish.py` 打包并上传；可在控制台绑定 GitHub 后加 `hosted-ci.yml` 自动上传 dev（调用 `hosted-build.yml`），但正式通道仍由本机 `stable` 或控制台切换 |
| `.github/workflows/` 调用 `store-ci.yml` 或 `store-channels.yml@latest` | GitHub Releases | 推 `main` 发 dev，推 `v<version>` tag 发 stable；不得再写 `hosted` 或使用 `hosted-ci.yml` |
| 同时存在两种路线 | 配置错误 | `check-project.py` 报错；先与开发者确认保留哪条，再移除另一条 |
| 两种都没有 | 尚未选择 | 首次发布前只向开发者询问一次并记录；本工作区推荐本机 hosted；用户没有 GitHub 账号或 `bash scripts/github-ready.sh` 未通过时推荐 hosted |

- 同一个 Gizlet ID 只能绑定一条路线，注册后不可切换。
- 选定结果要落到项目 `README.md` 或 `AGENTS.md`，直到有路线标记为止；本机路线由 `gizlet-publish.py create <slug>` 写入 `hosted`，GitHub 路线由 CI workflow 体现。GitHub 远程本身不等于已在 Store 注册。
- 不要把 `store-ci.yml` / `store-channels.yml@latest` 与 `hosted` 或 `hosted-build.yml` / `hosted-ci.yml` 混用；`hosted` 不写入 `manifest.json`。
- 首次创建前与开发者确认 `id`、名称和 slug；`id` 与 hosted 键创建后永久不变。slug 为 1–100 个 ASCII 字母、数字、`.`、`-`、`_`（不能仅为 `.` 或 `..`），按小写保存。仓库有 `--homepage` 时，在本机路线把 GitHub 仓库 Website URL 指向 `https://gizlet.io/<owner>/<slug>`（始终使用规范 `gizlet.io`，不用镜像；替换非 `gizlet.io` 的已有地址前先确认）。
- 创建后检查 `git diff gizlet.toml` 并提交绑定行；记录本次使用的 `gizlet/skill` 提交，便于追溯。

## 2. 项目交付物

### 2.1 清单与商店字段

游戏和应用必须提供完整商店页；`service` 无屏幕，可省略封面、截图、`controls` 和 `about`；`runtime` 为隐藏条目，可省略图标、封面、截图、`controls` 与 `about`。逐项核对以下字段（字段规则见 `references/store-listing.md` 与 `gizlet/gizlet` 的 `docs/gizlet-toml.md`）：

| 项目 | 要求 |
| --- | --- |
| `id` / `name` / `version` | `id` 全局唯一、小写反向域名（≤128）；`name` ≤80；`version` 为纯 SemVer（如 `0.1.3`），≤64 字符，不得带 `-` 或 `+` 后缀 |
| `kind` / `category` | `kind` 为 `app`（默认）、`service` 或 `runtime`；`category` 仅应用填写：游戏 `game`，工具/应用 `app`（默认）；服务和运行时省略 `category` |
| `platform` | 仅 `kind = "app"`；`native`（默认，自包含应用/游戏）、`port`（游戏数据经 `[[assets]]` 单独提供）、旧 `portmaster`（仅现有 `runtime-pm` 包）或模拟器平台（`nes`、`snes`、`gb`、`gba`、`pce`、`wswan`、`psp`、`dc`、`naomi`、`atomiswave`）；按 Schema 3/4/5 原样写入 manifest |
| `subcategories` | 使用官方小写 ID，规则见 `references/subcategories.toml`；不能与 `category`/`kind` 不匹配。`game`：`action`、`adventure`、`arcade`、`puzzle`、`platformer`、`rpg`、`racing`、`shooter`、`strategy`、`sports`、`simulation`、`casual`、`emulator`；`app`：`media`、`reading`、`productivity`、`learning`、`utility`、`developer`、`launcher`、`installer`；`service`：`network`、`sync`、`server`。旧 `tags` 先迁移再删除 |
| `description` | 一至两句、≤500 字符，先写体验和卖点；卡片会截断后文 |
| `descriptions` / `names` | 提供简体中文 `zh-CN`；名称有翻译时提供 `names`；其他 UI 语言（如 `zh-TW`、`ja`）同步补齐 |
| `icon` | 512×512 或更大的全出血正方形，不透明到边缘，不画圆角、内边距或阴影；64×64 仍可辨认。Store 接受 256×256，但 `check-project.py` 对低于 512×512 报警告，本项目按 512×512+ 交付 |
| `cover` | 16:9，至少 1280×720，推荐 1920×1080；全出血、主体居中、避免小字；不能是截图或图标加纯色底；640×360 仍可读 |
| `pattern` | 可选，512×512 无缝透明 PNG/WebP 瓦片，卡片按 128px、页头按 256px 平铺；源文件放 `store/` |
| `screenshots` | 3–8 张真实 4:3 截图，1024×768 或更大（如 1280×960）；同一 UI 语言、当前版本、无调试浮层或占位数据；核心玩法排第一 |
| `color` | `#RRGGBB`，取封面或图标主色 |
| `controls` | 覆盖实际使用的全部按键（`dpad`、`a`、`b`、`x`、`y`、`l`、`r`、`start`、`select`，最多 12 项），与实际绑定及 README 一致；每个动作提供简体中文 `actions` |
| `about` | 英文与简体中文 Markdown，说明玩法、特色、技巧和制作信息；不要写构建教程 |
| `license` / 素材权利 | `license` 用 SPDX 表达式（≤64 字符）；不得发布无授权的 ROM、BIOS 或商业素材，否则会被下架并触发三次侵权停权策略（<https://gizlet.io/dmca>） |
| `publish` | 默认 `true`；设为 `false` 会从 Explore、Store 搜索、精选与开发者页隐藏，但保留直接页面、链接安装与更新 |
| `background` / `permissions` | 仅 `kind = "app"`。`background = ["audio"]` 用于回主页后继续播放；`permissions` 声明应用需要的主机权限，并逐字复制到每个 manifest。安装不授予权限，各 profile 分别授权；首次设为主屏只自动启用 `apps.read`、`apps.launch`、`status.read`、`system.open`、`device.control`，`fs.external`、`saves.manage`、`packages.manage`、`assets.scan`、`store.install` 需单独授权（Kids 模式禁用） |
| `links` | 可选 HTTPS URL（≤300 字符），除 `website`、`mastodon` 外需匹配服务域名 |
| `web_play` | 仅公开应用且**没有** Web 包时可用，设为 `true` 让 Play online 打开 `https://OWNER.github.io/REPO/`；有 `wasm32-unknown-emscripten` 包时省略 |

- 权限完整列表：`apps.read`、`apps.launch`、`status.read`、`system.open`、`device.control`、`fs.external`、`saves.manage`、`packages.manage`、`assets.scan`、`store.install`。只声明实际使用的权限；`subcategories = ["launcher"]` 至少需要 `apps.read` 或 `apps.launch`（通常两者都要）；掌机 Store 安装器使用 `kind = "app"`、`category = "app"`、`platform = "native"`、`subcategories = ["installer"]`，常用 `["apps.read", "apps.launch", "assets.scan", "store.install"]`。
- 应用记录（`app`）若使用了新的 `background` 或 `permissions`，必须同步复制到每个 `manifest.json`；Gizlet OS 读 manifest 而非 `gizlet.toml`，两者不一致会导致发布失败。

### 2.2 包、资源槽与美术交付

- 项目提供 `./scripts/dev.sh run`（`service`/`runtime` 除外）、`build`、`test`、`package [TARGET...]`；`.gzl` 输出到 `dist/`，版本读取 `gizlet.toml` 的 `version`，不要在打包脚本中自行计算或追加版本后缀。掌机包至少声明 `aarch64-unknown-linux-gnu` / `lite`。
- 能在浏览器运行的应用应提供 `wasm32-unknown-emscripten` / `full`（`entry = "index.html"`）的 Web 包，并用 `./scripts/dev.sh web` 与 `test-web` 验证独立页面与无 `allow-same-origin` 的沙箱；仅当依赖掌机硬件、是 Store 安装器或依赖共享 `runner` 时才跳过，并必须在项目 `README.md` 说明原因。Windows/macOS 原生包为可选项，不添加无需说明；`service` 与 `runtime` 只交付掌机包。
- `manifest.json` 与 `CHECKSUMS` 由打包脚本生成并校验，使用 LF 换行（Windows 打包时注意 `newline="\n"`）。`schema` 只写在 `manifest.json`，按包选择 1–5：1/2/3 为基础与无资源槽包，3 用于 runtime、带 `platform`/`runner` 的包；4 用于所有引用槽都采用默认值的托管资源包；5 用于任一引用槽含 `kind = "file"`、`download = false`、`required = false`、`title`/`titles` 或 `detect` 的包。
- manifest 不写项目/商店字段（`hosted`、`subcategories`、`tags`、`cover`、`pattern`、`screenshots`、`about`、`links`、`controls`、`license`、`publish`、`web_play`）；`icon` 指向包内副本；`permissions`、`background` 与 `gizlet.toml` 一致；`args` 顺序、资源槽顺序保持；`CHECKSUMS` 每行为 `<sha256-hex>  <path>`。
- `.gzl` 命名 `<id>-<release-version>-<target>-<tier>.gzl`；根目录含 `manifest.json` 与 `CHECKSUMS`；ZIP 仅允许 stored/deflated，拒绝符号链接、设备、setuid、加密和 ZIP64。单个 `.gzl` 或 `.gzla` ≤2 GiB；包加挂载资源 ≤4 GiB 解压且 ≤20,000 条目；Web 包加资源压缩与解压均 ≤512 MiB。
- **`[[assets]]` 资源槽**（仅 `app`/`service`，最多 8 个，每个槽必须在至少一个 `[[packages]].assets` 中引用；`runtime` 禁止）：
  - `download = true`（默认）：用 `gizlet-publish.py pack-assets` 生成 `<id>-assets-<name>.gzla`（根含 Schema 1 `asset.json` 与 `CHECKSUMS`，无版本/平台字段）；`required = false` 为可选托管 DLC，安装时默认不下载。`--source NAME=DIR` 可指定源目录或根挂载。
  - `download = false`：玩家本地提供（如 PortMaster/ROM shell），**绝不打包或上传**，也不生成 `.gzla`；manifest 中省略 `size`/`sha256`；`kind = "file"` 必须 `download = false`。含必需本地槽会禁用 Web 播放并在商店页提示需要本地数据。
  - `[[assets.detect]]` 为声明式只读规则（最多 4 条，逻辑 OR），支持 `dirs`/`files`/`exclude`/`root`/`extensions`/`sha256`/`checks`/`steam_app_id`；发布前必须用 `gizlet-publish.py test-detect SCAN_PATH [--slot NAME]` 或 `check-project.py --test-detect SCAN_PATH` 对真实目录、文件或 `.zip` 样本验证，每个测试槽至少匹配一次。
  - `gizlet-publish.py upload` 会按 Schema 4/5 把解析后的槽元数据与版本写入包内 manifest 并更新 `CHECKSUMS`；不要手工修改包内版本、哈希或 `asset.json`。
- 游戏和应用包内 `icon.png` 须写入 manifest 的 `"icon": "icon.png"`（或其他包内路径）。
- 商店素材的源文件、SVG、生成脚本和截图脚本放在 `store/`，并提供 `store/README.md` 说明每个文件的来源与复现命令。
- 原创与第三方素材的来源、作者和许可证记录在项目 `ASSETS.md`。
- 每张图都要人工按实际尺寸检查：图标看 64×64 和 512×512，封面看 640×360 和原图，每张截图看原尺寸；检查模糊、裁切、杂乱、过期、风格不一致或占位内容。
- 项目 `README.md` 写清游戏/应用说明、操作方式、构建与打包命令、Web 包例外（如有）、默认键位以及发布记录。
- 字段和文案格式可参考 [`games/scrap-storm/gizlet.toml`](../games/scrap-storm/gizlet.toml)，素材组织方式可参考 [`games/scrap-storm/store/README.md`](../games/scrap-storm/store/README.md)；新项目必须自行准备对应素材和文案，不能直接照搬。

## 3. 本地验收硬门槛

上传前必须全部满足，不能以“后面再修”跳过：

- [ ] **测试**：在目标项目运行 `./scripts/dev.sh test`（或项目等价测试），通过自测、交叉编译、打包装校验。
- [ ] **打包**：运行 `./scripts/dev.sh package`，确认 `dist/*.gzl` 与 `gizlet.toml` 的 `[[packages]]` 对应，包内 `manifest.json` 与 `CHECKSUMS` 一致，`schema` 与 `kind`、`platform`、`runner`、`permissions`、`background`、`assets` 符合当前规范。
- [ ] **官方检查**：在目标项目目录运行 `python3 "$SKILL_DIR/skills/gizlet-dev/scripts/check-project.py" .`（或从 skill 目录运行 `python3 scripts/check-project.py PROJECT_DIR`，需 Python 3.11+），要求 **0 error**；warning 必须有明确、非阻断的依据。例如无 Web 包但 README 已说明原因（或属于 runner 应用/Store 安装器）、图标低于 512×512 的警告等属于可接受提示；字段缺失、尺寸错误、清单不一致、权限不同步等 error 必须修复。项目声明 `[[assets.detect]]` 时追加 `--test-detect SCAN_PATH` 验证。
- [ ] **版本与路线**：`gizlet.toml` 的 `version` 为纯 SemVer；已有 stable 发布后继续开发新版本时，先按语义提升基础版本（如 `0.1.3` → `0.1.4` 或更高）；路线标记唯一且无冲突。
- [ ] **工作区卫生**：`git diff --check` 通过；检查 `git status` 与 `git diff`，不要提交 `build/`、`dist/`、临时 skill 检出、token、API key、`.env` 或其他敏感信息。
- [ ] **资源槽（如适用）**：`pack-assets` 生成的 `.gzla` 与声明一致（`asset.json`/`CHECKSUMS` 正确，`download = false` 槽不产生 `.gzla`）；`test-detect` 对真实样本验证通过；本地槽路径无重叠冲突。
- [ ] **素材与版权**：素材已在实际尺寸人工检查；无未授权 ROM/BIOS/商业素材进入 `.gzl` 或 `.gzla`；`ASSETS.md` 与 `store/README.md` 完整。
- [ ] **真机**：UI、输入、音频、存档、后台音频、权限确认、服务生命周期等按 `AGENTS.md` 在真机验证；主机测试和 `--self-test` 不能替代真机结论。

## 4. 本机 hosted 发布步骤

以下命令在目标项目目录执行；`SKILL_DIR` 指向 1.1 的固定提交检出。脚本要求 Python 3.11+，若系统 `python3` 较旧，可用 `uv run --python 3.12` 调用同一脚本。所有子命令支持 `--project DIR` 和 `--repo KEY`（`gizlet.io/<owner>/<slug>` 或 `github.com/<owner>/<repo>`）。

### 4.1 登录

```sh
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" login
```

- 首次发布或命令提示 `Not signed in` / 凭据被拒时执行；为等待用户授权预留至少 15 分钟（可在后台运行）。
- 在用户语言中请用户在浏览器核对页面显示的代码并点击 **Allow**；绝不索要密码、验证码或 token。
- 需要新账号时让用户先在 gizlet.io 注册并确认邮箱或关联 GitHub/X/Discord 登录。
- token 只保存在 `~/.config/gizlet/publish.json`（权限 0600；Windows 为 `%APPDATA%\Gizlet\publish.json`），只能上传构建和切换该账号 Gizlet 的 stable；90 天不活动后过期，用户可在账号设备列表撤销；`logout` 遗忘本地 token。CI 可改用 Account → Security 创建的有 `publish` scope 的 `GIZLET_API_KEY`（优先于本地 token，即使已 `logout`）。token 不得提交、复制到仓库或发给他人。
- WSL 下 `xdg-open` 可能无法调起浏览器；按 `~/.codex/windows-wsl.md` 使用 Windows PowerShell 7 打开脚本打印的 URL，或让开发者手动打开。授权中断后在有效期内重新执行即可继续同一代码。
- 脚本首次尝试 gizlet.io，失败时按 `sites.gizlet.io` TXT/DoH 选择官方镜像，也可用 `GIZLET_SITE` 指定；镜像下链接域名可能为 `gizlet.cc`，但 Store key 仍为 `gizlet.io/...`，token 跨镜像有效。

### 4.2 首次创建 hosted 条目

```sh
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" create <slug>
```

- 仅在首次发布且与开发者确认 slug 后执行一次；账号默认最多创建 20 个 hosted 条目；`id` 已存在会返回 `id_taken`。
- 命令根据 `gizlet.toml` 的 `id`、`name`、`version` 创建 `gizlet.io/<handle>/<slug>`，并写入顶层 `hosted = "gizlet.io/<handle>/<slug>"`。slug 为 1–100 个 ASCII 字母、数字、`.`、`-`、`_`（不能仅为 `.` 或 `..`），存为小写。
- 检查写入结果后提交 `gizlet.toml`；该标识和路线之后不可更改。
- 如果项目还在 GitHub 上，可在仓库存在时把 Website URL 设为 `https://gizlet.io/<handle>/<slug>`（规范域，不用镜像；先确认再替换其他域名）。

如果 hosted 项目还要绑定 GitHub 自动上传 dev：由开发者在发布控制台（Account → Gizlets 或桌面 Launcher 的 Developer → My Gizlets）绑定仓库（Agent 不能绑定，publish token 会得到 `403 browser_required`；仓库需 admin/maintain 权限，私有仓库需 Gizlet GitHub App，已被 GitHub gizlet 使用的仓库不能绑定），再按官方模板 `assets/hosted-ci.yml` 添加 `.github/workflows/hosted-ci.yml`（调用 `hosted-build.yml`，需 `id-token: write`；PR 只构建测试，默认分支推送上传 dev）。不得添加 `store-ci.yml` / `store-channels.yml@latest`；OIDC token 不能切换 `stable`，`stable` 仍由本机或控制台切换。

### 4.3 打包并上传 dev 构建

```sh
./scripts/dev.sh test
./scripts/dev.sh package
# 有 download = true 的 [[assets]] 时：
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" pack-assets
# 有 [[assets.detect]] 时：
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" test-detect <样本路径> --slot <slot>
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" status
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" upload
```

- 先用 `status` 确认目标 key、`stable_tag`、`dev`、构建号与可复用资源包；在项目外不带 `--repo` 时 `status` 列出账号的 hosted Gizlet。
- `upload` 读取 `dist/`（默认，`--dist DIR` 可改）中每个 `[[packages]]` 同 `id`/`target`/`tier` 最近修改的 `.gzl`，等待 Store 校验最长 10 分钟；它预留构建号 `#N`，把 `manifest.json` 和 `CHECKSUMS` 中的版本零拷贝更新为 `<version>-dev.N`，按 Schema 4/5 写入解析后的资源槽元数据，上传商店素材、可下载 `.gzla` 与全部声明的 `.gzl`。
- 不要手工解包修改包内版本、资源元数据或 `CHECKSUMS`；也不要为“正式版”重新打包。正式发布只需移动 `stable` 指针。
- `--reuse-assets` 跳过未变化的可下载资源包（优先复用最近 ready 版本中 `name`、`mount`、`kind` 匹配的包）；`--reuse-art` 复用最近 ready 版本中路径匹配的美术文件。缺失文件即使不加参数也可能被复用；修改了资源或美术时必须提供新文件并去掉相应复用参数。
- 每个 gizlet 每 24 小时最多 50 次构建。上传中断或超时后先运行 `status` 查看 tag 与错误；`failed` 时修复源码、重新 `dev.sh test` 和 `package`，再 `upload` 生成新构建。上传成功后记录输出中的构建号、tag 和平台列表。

### 4.4 切换正式通道

```sh
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" stable --tag vX.Y.Z-dev.N
```

- 仅在用户明确要求“发布稳定版/正式版/上架”时执行；首次发布也要等用户确认或按其明确指令切到 stable。
- 先用 `status` 选择已测试、状态为 `ready` 且 `promotable` 的构建；带 tag 执行可避免新 CI 构建改变选择。未指定参数时脚本选择带 `latest` role 的 ready 构建，再回退到第一个 promotable ready 构建，可能是之前的 stable。
- 本机 hosted 的 `stable` 是移动 `stable_tag` 指针，目标仍是已 `ready` 的 `vX.Y.Z-dev.N`，不会新建 `vX.Y.Z` tag 或重新打包；包字节、SHA-256 和构建号保持不变。也可用 `--build N` 指定构建。
- **回滚注意**：Store 通常把旧 tag 记入 `previous_stable_tag`；如果本次切换使用了不同的 `.gzla` 资源包，Store 可能立即回收旧资源包并清空 `previous_stable_tag`，导致无法回滚。仅代码更新且资源包相同时保留回滚。保留旧版本源码和资源以便重建。
- 回滚前先 `status` 确认旧构建仍 `ready` 且 `promotable`，再执行 `stable --tag <旧tag>` / `stable --build <N>`。若返回 `not_promotable` 或 `source_not_mirrored`，刷新 `status` 查看错误；旧文件已被回收时，重新构建并上传旧版本的新构建，验证后再切换。
- 上传失败时不要改远端包；修复源码、重新 `dev.sh test` 和 `package`，再 `upload` 生成新构建。

### 4.5 GitHub Releases 路线（仅在开发者明确选择时）

1. 运行 `bash "$SKILL_DIR/skills/gizlet-dev/scripts/github-ready.sh"` 检查 GitHub CLI、登录与 `workflow` scope（`--install` / `--login` 可辅助安装和登录）；按 `references/release-github.md` 确认仓库访问权限、owner、名称、可见性与 Website URL。
2. 仓库 Website URL 指向规范分享页 `https://gizlet.io/github.com/<owner>/<repo>`（小写，始终 `gizlet.io` 而非镜像）；私有仓库需在 GitHub 为 Gizlet GitHub App 授权该仓库。
3. 添加 `.github/workflows/store-ci.yml`（调用 `store-channels.yml@latest`）；不要在 `gizlet.toml` 写 `hosted`，也不要添加 `hosted-ci.yml`。保留 `concurrency`、`push` 不加路径过滤；每个打包 job 在 checkout 后执行 `gizlet/.github/.github/actions/version@latest`，release job 授予 `contents: write` 与 `id-token: write`。不要手写 tag/Release 创建步骤。
4. 推 `main` 自动发布 `<version>-dev.<run>` 到 dev（仅 PR 时只测试打包）；在 `main` 的历史提交上推 `v<version>` tag 发布 stable。正式发布后按语义提升 `gizlet.toml` 的 `version`。
5. 使用 `https://gizlet.io/api/v1/gizlets/github.com/<owner>/<repo>/...` 验证；商店素材、本地验收和真机要求与本机路线相同。GitHub 路线也支持本机直接上传（需关联的 GitHub 账号具 `admin`/`maintain` 权限）。失败时重试最新 `main` 运行，或用 `gh workflow run store-ci.yml --ref vX.Y.Z` 针对正式 tag 重跑。

## 5. 发布后验证与记录

上传或切换 `stable` 后，不能只看脚本成功退出；必须完成以下核对。

### 5.1 状态与 API

```sh
python3 "$SKILL_DIR/skills/gizlet-dev/scripts/gizlet-publish.py" status
curl -fsS 'https://gizlet.io/api/v1/gizlets/gizlet.io/<owner>/<slug>/releases/<tag>'
curl -fsS 'https://gizlet.io/api/v1/gizlets/gizlet.io/<owner>/<slug>/install?target=aarch64-unknown-linux-gnu&tier=lite&split=2&channel=dev'
curl -fsS 'https://gizlet.io/api/v1/gizlets/gizlet.io/<owner>/<slug>/install?target=aarch64-unknown-linux-gnu&tier=lite&split=2&channel=stable'
```

- `status` 确认 `stable_tag`、`previous_stable_tag`、dev、构建号、绑定仓库、可复用资源与可见性；GitHub 路线看对应 GitHub Actions 与 Store 状态。
- Release 响应必须为目标 tag 的 `ready` 状态，并核对 `packages`、`visibility`、`visibility_reason`。
- `/install` 必须覆盖项目声明的每个 `target` / `tier`（含 Web 包），以及 `dev` 和 `stable` 两个通道；核对 `tag`、`package` URL、`package.assets`（资源槽哈希）与 `runtimes[]` 等字段。支持资源槽的客户端传 `split=2`（旧客户端仅支持 Schema 4 共享包时 `split=1`）；省略 `split` 可能返回 `409 launcher_upgrade_required`，需更新掌机 Launcher。
- `channel=dev` 选择 SemVer 最高的兼容 ready 版本（可能高于或低于最近一次上传，正式版也参与比较）；`channel=stable` 是默认值，要求存在 `stable_tag`，优先返回它，缺目标时可能回退到旧 stable 或兼容的正式 GitHub Release；尚无 stable 时默认通道可返回 `404`。缺失某个 target 时可能解析到更旧的构建，必须核对返回的 `tag`。
- 使用镜像时，分享链接可能显示镜像域名，但 Gizlet 键和 API 仍使用规范的 `gizlet.io/...`；验证时以规范域名和 `status`/脚本输出为准。
- 发布失败或中断时，先查 `status` 和各构建错误，再决定重传或重跑；不要手工伪造构建状态。

### 5.2 分享页、可见性与商店素材

- 打开 `https://gizlet.io/<owner>/<slug>`（或脚本输出的短链），检查名称、中文描述、封面、图标、截图、`about`、`controls`、权限卡片与背景音频标记均正确且资源可访问。
- 用简体中文环境检查（如 `Accept-Language: zh-CN`）确认中文名称和描述生效。
- 有 Web 包时，打开 `https://gizlet.io/play/gizlet.io/<owner>/<slug>` 验证可玩性；只在实测可玩后提供该链接。
- 核对可见性并分别汇报：`listed`（可出现在公共列表）、`published`（已通过检查，无警告的公开应用可进入 Explore；掌机 Store 列表由编辑精选）、`unpublished`（开发者 `publish = false` 隐藏但保留页面与链接安装；管理员下架则隐藏页面和社区功能）、`blocked`（停止下载、安装与更新）。
- 区分三件事：**链接可安装**、**审核通过**、**已进入掌机 Store 列表并成功下载安装运行**。没有实际验证前不得写后两项。

### 5.3 真机验证

- UI、输入、音频、存档、后台音频、权限确认、服务生命周期及商店安装行为必须按 `AGENTS.md` 的真机环境约定验证；主机测试和 `--self-test` 不能替代真机结论。
- 先通过 RemoteOps 做只读检查；需要 Launcher/DRM 或 `gizlet install/start` 时按 `AGENTS.md` 使用 root SSH。服务以非 root 用户运行，状态只写入 `$GIZLET_STATE_DIR` / `$GIZLET_SAVE_DIR`。
- 记录实际执行的设备、系统版本、场景和结果；未执行的项标为待确认。

### 5.4 写入项目 README

每个项目在 `README.md` 中维护“发布”和“验收记录”，至少包括：

- Gizlet ID、发布路线、`hosted` 标识、分享/安装页链接。
- 本次使用的 `gizlet/skill` 提交、构建号、`tag`、是否已切 `stable`、可见性、审核状态。
- 主机测试、官方 `check-project.py`（含 `--test-detect` 如适用）、HTTP 安装 API（含 `split=2`）、素材人工检查结果。
- 真机结果（含商店下载/安装/运行）；未确认项明确写“待确认”，不要把“链接可安装”写成“已上架”。

`games/scrap-storm` 的记录可作为格式参考：本机 hosted、`gizlet.io/jark006/scrap-storm`、构建 `#1`（`v0.1.3-dev.1`）、已切 stable、商店审核通过并已在掌机通过商店下载安装运行。

## 6. 更新、回滚与提交

- 更新顺序：修改代码/素材 → 按语义提升 `gizlet.toml` 基础版本（已发布 stable 后继续开发新版本时必须提升）→ 更新清单与 manifest 副本（`permissions`、`background` 等）→ `./scripts/dev.sh test` → `./scripts/dev.sh package` →（有资源槽时 `pack-assets` / `test-detect`）→ `check-project.py` 0 error → `upload` → 验证 → 用户要求时 `stable`。
- 回滚只移动 `stable` 指针到旧 ready 且 `promotable` 的 tag/build，或重新上传旧版本的新构建；不要修改已发布字节或手工伪造构建状态。改变 `.gzla` 资源包的版本可能使旧资源被回收，无法直接回滚到旧 tag。回滚后修改源码需重新验证并上传新构建。
- 提交前：`git diff --check`、检查 `git status`；只提交应版本化的文件：源码、`gizlet.toml`、`store/` 源素材与生成脚本、`ASSETS.md`、`store/README.md`、项目 README 发布记录和 `docs/`。不要提交 `build/`、`dist/`、临时 skill 检出、token 或 API key。
- 提交说明用简洁中文，聚焦本次发布内容；除非用户明确要求，不要 commit 或 push。推送后若使用 GitHub Releases 路线或绑定了 `hosted-ci.yml`，检查对应 workflow 是否针对正确提交运行。
