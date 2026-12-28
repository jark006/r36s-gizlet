# 代码、运行库与内容许可研究

研究日期：2026-12-29；研究者：`platform_research`。供 P06-01／P06-02 的主 Agent 决定与集成，不改变任何既有许可证，不宣称游戏包已经完成许可验收。

## SDK 的真实现状与可实施方案

当前仓库根目录与 `sdk/` 均没有 `LICENSE`。`git log --all -- LICENSE sdk/LICENSE` 没有历史记录。SDK 初次加入提交为 `f14382c`，后续涉及 SDK 的提交为 `f4699a0`，Git 作者均为 `JARK006 <jark006@qq.com>`。初次提交的 SDK 文档只列 raylib／device-input 许可；同次提交中的 `apps/sdk-demo/LICENSE` 明确为 `Copyright (c) 2026 JARK006` 的 MIT，但其所在路径不能自动授权 SDK。

Git 作者信息为工作区来源证据，不能单独证明所有文件都属于该作者。当前 `sdk/third_party/` 已明确登记上游；SDK README 将自有实现描述为对旧工作区 runtime 的移植／重实现。因此应区分 SDK 自有代码与第三方目录，不对整个仓库套用一条 MIT。

用户已选择新游戏代码 MIT，并已全权授权后续设计与工程决策。建议由主 Agent 在 P06 明确记录以下采用结果，无需将这个可逆的许可整理工作再次变成逐项用户批准流程：

- 为 `sdk/` 增加仅适用于自有 `src/`、`include/`、`tests/`、`scripts/` 的 MIT，保留 `Copyright (c) 2026 JARK006`。
- 明确排除 `sdk/third_party/`，其上游许可原样保留；已有示例、其他游戏的许可证不改变。
- 在新游戏包内带 SDK MIT、游戏 MIT、实际链接第三方通知；在 README／ASSETS 中注明源代码与创作内容的不同许可范围。
- 如果后续发现某个 SDK 文件实际复制自第三方，应为该文件保留来源与原许可，并修正上述范围，不能用 Git 作者归属掩盖第三方来源。

这是可实施方案，尚未修改 SDK 许可或视其为已采用 MIT。

## 原生包的真实依赖与通知

| 组件 | 当前证据／许可 | 实际交付处理 |
| --- | --- | --- |
| 新游戏自有 C++／脚本 | 用户 D009 选择 MIT | 游戏 `LICENSE` 保留 JARK006 版权，包内放完整 MIT |
| SDK 自有代码 | 当前无明确 LICENSE | 按上节落实后才记录为 MIT，并放包内通知 |
| raylib 6.0 | `sdk/third_party/raylib/LICENSE`，zlib，2013–2026 Ramon Santamaria | 保留原文与来源；不声称自作，改过的源文件明确标注；原生包动态使用 Runtime 1，无需另打包设备 raylib `.so` |
| device-input 2.1.0 | `sdk/third_party/device-input/LICENSE`，MIT，2026 gizlet；提交 `fa2b362` | 静态链接也要保留完整 MIT 与版权 |
| device-input 的 Rust 依赖 | 下方实际 `cargo tree` 与缓存许可 | 逐项复制实际版本的 MIT／COPYING 通知，不能只有 device-input 那一份 MIT |
| Rust 标准库与内含依赖 | 当前 `rustc 1.97.0 (2d8144b78 2026-07-07)`，官方 `COPYRIGHT-library.html` | 保留该 Rust toolchain 的完整标准库版权报告和对应 `licenses/`，避免将所有内含代码概括成 MIT |
| libstdc++／libgcc | GCC 15.2.0，GPL-3.0-or-later + GCC Runtime Library Exception 3.1 | 保留 GCC 版权／GPL3／Runtime Exception 原文，记录使用正常 GCC 编译的独立 Target Code；不把运行库本身改标 MIT |
| libc／libm 等设备库 | 原生 ELF 动态链接，设备提供 | 用 `readelf -d` 核对 NEEDED；不将系统 `.so` 复制进包，也不将系统运行时误列为自有内容 |

当前执行结果：

```text
cargo tree --offline --locked --features capi,evdev \
  --target aarch64-unknown-linux-gnu --edges normal

gizlet-device-input v2.1.0
├── libc v0.2.191
└── serde_json v1.0.154
    ├── itoa v1.0.19
    ├── memchr v2.8.3
    ├── serde_core v1.0.229
    └── zmij v1.0.23
```

这里列的是实际启用的 normal 依赖，不把 Cargo.lock 中未启用的 raylib-sys、bindgen、构建依赖计为必然交付代码。每个包的许可文件均已在本机缓存核实：

```text
/home/jark006/.cargo/registry/src/index.crates.io-1949cf8c6b5b557f/
  libc-0.2.191/LICENSE-MIT
  serde_json-1.0.154/LICENSE-MIT
  itoa-1.0.19/LICENSE-MIT
  memchr-2.8.3/LICENSE-MIT
  memchr-2.8.3/COPYING
  serde_core-1.0.229/LICENSE-MIT
  zmij-1.0.23/LICENSE-MIT
```

libc 的 MIT 原文保留 `The Rust Project Developers`；memchr 的 MIT 原文保留 `Copyright (c) 2015 Andrew Gallant`。部分 crate 的 MIT 文件只有许可正文，没有单列作者行，应原样保留，结合 crate 元数据记录来源，不替其编造版权人。双许可证 crate 可以选用实际提供的 MIT 分支；额外的 COPYING 和单文件特殊声明仍需核对实际代码与版本。

Rust 运行库来源：

```text
/home/jark006/.rustup/toolchains/stable-x86_64-unknown-linux-gnu/
  share/doc/rust/COPYRIGHT-library.html
  share/doc/rust/licenses/
```

上述报告包含 Rust std、backtrace 及其他标准库内含依赖的详细版权与许可；复制完整报告与许可证目录是本项目可重复、低维护成本的通知方案。若构建改用另一 Rust toolchain，通知也必须取自同一 toolchain。

### 静态 C++ 运行库的适用条件

`aarch64-linux-gnu-g++ -print-file-name=libstdc++.a` 与 `-print-file-name=libgcc.a` 当前分别返回：

```text
/usr/lib/gcc-cross/aarch64-linux-gnu/15/libstdc++.a
/usr/lib/gcc-cross/aarch64-linux-gnu/15/libgcc.a
```

`dpkg-query` 核实 `g++-15-aarch64-linux-gnu`、`libstdc++-15-dev-arm64-cross`、`libgcc-15-dev-arm64-cross` 均为 `15.2.0-16ubuntu1cross1`。本机 `/usr/share/doc/gcc-15-aarch64-linux-gnu/copyright` 明确将 libgcc 与 libstdc++-v3 列为 GPL3+，附 GCC Runtime Library Exception 3.1。

Exception 第 1 节允许将 Runtime Library 与 Independent Modules 组成、且全部由 Eligible Compilation Processes 生成的 Target Code 按独立模块许可分发。当前构建脚本使用正常 GCC 编译与链接，无修改 GCC、无非兼容的中间表示优化插件；游戏／SDK 属于独立模块的预期用法。因此静态 C++ 运行库不要求将游戏改成 GPL，也不能据此把运行库自身说成 MIT。

包内建议带 `/usr/share/common-licenses/GPL-3` 及上述 copyright 的完整 Exception 段，并在第三方说明保留实际编译器、版本、运行库来源和源码来源 `https://gcc.gnu.org/`。只发布这一符合 Exception 的组合 Target Code，不另行分发修改过的运行库源码或独立库；若后续修改运行库，重新审查对应 GPL 条件。

## Web 包的额外通知

Web 静态链接 raylib 和 Emscripten 支持代码，不能照搬原生“动态系统提供”的说明。

| 组件 | 已核实来源 | 建议交付 |
| --- | --- | --- |
| raylib 6 Web 静态库 | tag `6.0` / `dbc56a87da87d973a9c5baa4e7438a9d20121d28` | zlib 原文；保留所编入第三方解码与图像模块通知 |
| Emscripten 4.0.23 JS／支持代码 | `/home/jark006/.cache/energy-island-tools/emsdk/upstream/emscripten/LICENSE` | 完整原文，其中含 Emscripten MIT／NCSA 和 Node 来源片段 |
| musl libc | 同工具链 `system/lib/libc/musl/COPYRIGHT` | 原文，包含 Rich Felker 等作者与单文件说明 |
| libc++／libc++abi／compiler-rt／libunwind | 同工具链 `system/lib/<name>/LICENSE.TXT` | 实际链接者的完整 Apache2 + LLVM Exception 及原文件其他通知 |
| 官方 Web input | `gizlet/device-input` MIT，服务 `/sdk/input/1.js` | 网页使用官方服务；若本地测试缓存／发布包实际复制模块，保留对应 device-input MIT |

raylib 源中的 stb 系列文件明确提供 MIT／Unlicense 双许可，可采用 MIT 并保留对应原文；miniaudio、dr_flac、dr_mp3、dr_wav 当前提供 MIT-0／Public Domain 分支，应保留实际源码末尾原文。`src/external/glfw/LICENSE.md` 为 zlib。最终哪些模块实际编入，由正式链接与 raylib 配置确认，不能只凭文件存在就称其全部运行在游戏中。保留本次 raylib 源版本对应的完整 external 通知集合可减少遗漏。

仅作为开发工具使用的 Playwright、Chromium、fonttools、emsdk 安装器不随游戏分发；开发工具版本与许可登记在制作管线，不能无端扩大游戏包依赖清单。

## 字体与子集许可

当前系统源文件：

```text
/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc
/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc
/usr/share/doc/fonts-noto-cjk/copyright
```

`fonts-noto-cjk` 实际版本为 `1:20240730+repack1-1build1`。用 fonttools 读取 collection 已确认 SC face 索引为 `2`（JP=0、KR=1、SC=2、TC=3、HK=4）。SC face 原始字体 name table 的版权为 `© 2014-2021 Adobe (http://www.adobe.com/).`，许可字段为 SIL Open Font License 1.1，许可链接 `http://scripts.sil.org/OFL`。Debian copyright 另列 Google Corporation 2010–2012；正式分发保留源字体的实际版权与完整 SIL OFL，不删除或替换为 JARK006。

OFL 第 2 条允许随软件捆绑／嵌入／销售，但必须包含版权和许可；第 5 条要求字体及修改版继续完整使用 OFL，不能改成 MIT；第 3 条限制修改版使用 Reserved Font Name。子集删除 glyph 属于 Modified Version。建议生成字体时主动改 family/full/PostScript name 为 `Energy Island Sans`／`EnergyIslandSans-Regular` 等自有名，保留原作者、许可与来源字段，并记录“由 Noto CJK SC 制作的子集”；无需声称已取得字体品牌命名授权。

正式子集由全部中英文运行时文案＋数字／符号／备用字符的统一清单生成，不只扫描当前屏幕。`fonttools==4.60.1` 已在工具 venv 内；生成脚本属于自有工具代码，输出字体仍为 OFL。字体渲染形成的截图、UI 图像与文本内容不因使用字体而必须套 OFL。

不要复制 Debian `debian/*` 包装脚本并将其当字体许可；该路径为独立 GPL3+，本项目只使用源字体与其 OFL 通知。

## 原创新内容的独立条款提案

下面是供主 Agent采用的具体提案，尚未写入游戏正式许可：新模型、原创程序化音乐／音效、角色／场景美术、剧情和对白保留 `Copyright (c) 2026 JARK006`。代码 MIT 与内容许可并列；生成器代码 MIT 不使生成的创作内容自动变成 MIT，嵌入 C++ 的对白仍属于内容。

建议新增 `CONTENT-LICENSE.zh-CN.md` 并明确：

1. 允许玩家下载、安装、运行和备份本游戏，并以完整游戏包或保留来源的游戏改版形式复制、分发本游戏原创内容；保留 JARK006 版权、内容许可和第三方通知。
2. 允许分享游戏截图、实况、录像与评价；允许为制作和维护本游戏而修改原创内容。
3. 未经另行许可，不允许将原创模型、音乐、音效、角色或剧情作为独立素材库再分发，或直接用于其他作品；不授予角色／名称／标志的商标或背书权。
4. 第三方字体、库、素材不受本条款覆盖，继续适用各自许可。本文不宣称对第三方拥有权利。
5. 允许内容随本游戏分发的条件与“代码 MIT 可复用”分别说明，保留合理的无担保条款。

此提案满足“保留版权且允许游戏分发”，不会把原创内容默认放入 CC0 或 MIT。主 Agent可在现有全权授权下采用或调整并记录 D 系列决策；不需要向已经明确不再参与流程的用户重新发许可问卷。

## 资源管线的登记与验收方案

每项内容在 `ASSETS.md` 或机器可读资源清单登记稳定 ID、类型、原创／第三方、源路径、生成脚本与版本／固定 seed、运行时输出路径、哈希、作者／来源、许可与包内通知路径。模型、音效、叙事与字体的许可分别登记；不把“由工具生成”当作许可证明。

模型管线核对源形状／颜色定义、顶点与碰撞格式、稳定资源 ID、导出可重复性及运行时实际使用；声音管线保留旋律／和声／合成参数、WAV 输出采样率与峰值、循环点；叙事保留可编辑文本与双语索引；字体保留字符清单、源字体哈希、SC face 索引、改名和子集参数。包内清单检查所有实际输出都有来源与许可，所有需要随包分发的通知均存在。

P06-01 需要主 Agent落实 SDK 自有许可和原创内容正式条款；P06-02 明确资源格式与导出；P11 对同一候选的 ELF／wasm／资产清单再次验收。当前没有能源岛游戏包，因此最终链接后的来源集合和包内通知完整性仍为待验证。研究未修改系统或仓库许可证，也未进行提交／推送。
