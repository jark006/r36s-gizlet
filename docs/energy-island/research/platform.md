# Web 工具链准备与 SDK 技术探针

本报告为 P06 前的独立工具链研究。依据用户全权授权开展，不替代 G06，也不代表游戏工程、垂直切片或真机验收已经完成。研究者：`platform_research`；集成与阶段结论由主 Agent 负责。

## 固定来源与实际环境

核对日期：2026-12-29。使用官方 `gizlet/skill` 提交 `662b75076cebcbc89ce2a69692c6822e8fbb6a76` 的 `SKILL.md`、`references/distribution.md`、`references/desktop-input.md` 与 `assets/handheld.js`。

| 项目 | 固定版本／来源 | 本机路径与实际结果 |
| --- | --- | --- |
| Emscripten | `4.0.23`，SDK artifact `aaa43392544d695232b70eda706d751f18980c2a`；MIT | `/home/jark006/.cache/energy-island-tools/emsdk/upstream/emscripten/em++`；`emcc --version` 成功 |
| emsdk 元数据 | SSH 克隆 `emscripten-core/emsdk`，检出 `8a318c8b9a41a21936328f0fdff3498d46b7b518` | 同目录；未改 shell 启动配置 |
| raylib | 官方 tag `6.0`，提交 `dbc56a87da87d973a9c5baa4e7438a9d20121d28`；zlib | `/home/jark006/.cache/energy-island-tools/raylib/`；WebGL2 / GLES3 静态库构建成功 |
| raylib Web 库 | 由上项源代码生成 | `/home/jark006/.cache/energy-island-tools/raylib-web/libraylib.web.a` |
| Python 工具环境 | `uv venv --python /usr/bin/python3`；Python `3.14.4` | `/home/jark006/.cache/energy-island-tools/venv/bin/python` |
| Playwright | `1.56.0`，Apache-2.0 | 上述 venv；本机 Ubuntu 26.04 需下载 Ubuntu 24.04 fallback |
| Chromium | Headless Shell `141.0.7390.37`，Playwright build `1194` | `/home/jark006/.cache/energy-island-tools/browsers/chromium_headless_shell-1194/chrome-linux/headless_shell`；启动成功，WebGL2 实际可创建 |
| 字体子集工具 | `fonttools==4.60.1`，MIT | 上述 venv 内 `pyftsubset`；Noto CJK SC 子集导出成功 |
| 官方 Web 输入 | `/sdk/input/1.js` 当前重导出不可变 `/sdk/input/2.1.0/index.js`；device-input MIT | 模块缓存 `/home/jark006/.cache/energy-island-tools/sdk-input-2.1.0/`；仅供本地测试服务，游戏页面继续引用官方 `/sdk/input/1.js` |

工具、下载、探针和浏览器均在 WSL home ext4 内。未用 `sudo`、Windows 程序、外部服务发布或游戏源码改动。安装器初次默认选择 Python 3.10 的工具 venv 已重新创建为 3.14.4；最终验证使用新环境。

## SDK 可以直接复用的部分

隔离探针编译了当前 SDK 的 `env.cpp`、`clock.cpp`、`display.cpp`、`render_target.cpp`、`gfx.cpp`、`font_store.cpp`、`math3d.cpp` 与 `render3d.cpp`。与 raylib 6 Web 静态库一起以 C++23、`-Wall -Wextra -Wpedantic -Werror` 编译成功。

浏览器实际显示 SDK 3D 着色器、旋转三角形、中文、拉丁字母和数字。SDK 已通过 `rlGetVersion()` 选择 GLES3 shader，WebGL2 对应 `#version 300 es`，无需改写渲染器。`std::filesystem` 和 SDK 字体加载在 Emscripten 内存文件系统可用。

源 raylib 的 `stb_vorbis.c:1404` 产生一次 `-Wtautological-compare` 警告，属于未改动上游解码代码；静态库成功生成。游戏及 SDK C++ 编译仍保持 `-Werror`。

## Web 正式集成需要补齐的契约

| 缺口 | 建议实现 | 必须验证 |
| --- | --- | --- |
| SDK `scripts/build.sh` 目前仅 host/aarch64 | 在 P06 由指定维护者增加 Web 编译路径，或项目脚本调用 SDK Web source list；不把原生 Rust 静态库链接进 wasm | 干净构建、工具缺失错误、固定 source revision |
| `input.cpp` 目前依赖原生 Rust C ABI | Web 条件分支从官方 `guest().poll()` 取已映射状态，通过 `InputSample` / `apply_sample` 维护 pressed/released 与 move/look；不写 DOM 键位表或复制映射规则 | 短按、长按、A/B、自定义映射、摇杆、失焦释放 |
| `GameLoop::run` 使用阻塞 `while` | 浏览器入口改用 `emscripten_set_main_loop_arg` 或 requestAnimationFrame + 一帧回调；原生保持现有主循环 | 运行时不会阻塞 guest 消息、音频、页面交互 |
| `Display::focused()` 在隔离 iframe 中不能代表玩家焦点 | Web 使用 `guest().active()`，inactive 时停模拟与消费性动作并暂停音频 | 宿主失焦/隐藏、恢复不产生大步长或误输入 |
| 原生 `save_write_text` 只写内存文件系统 | 平台适配读写同一游戏快照；Web `await guest.ready` 后读取 `guest.storage`，更新经官方 storage 提交 | 普通页刷新、宿主页重建 iframe、损坏档与旧档、保存错误状态 |
| Web 页面资源路径 | 使用相对路径及唯一官方根路径 `/sdk/input/1.js`；加载 wasm、字体、音频不依赖跨站资源 | 路径前缀、无 allow-same-origin、实际 CSP |
| 小屏/可调整画面 | 读取官方 handheld viewport 与 `gizlet:resize`，按实际画布调整渲染尺寸和 UI | 640×480、1024×768、720×720、独立页与宿主页 |
| 首次音频授权 | 在玩家动作后解锁 AudioContext，保持音乐/效果的暂停恢复 | 无授权启动、交互后解锁、失焦恢复、无音频设备 |

官方 `guest.storage.setItem` 返回 `undefined`：它同步更新内存缓存，并在 hosted 模式发出 `postMessage` 交给宿主，没有落盘完成确认 API。游戏界面应准确表达“已提交保存”，不能虚构宿主落盘确认；正式存档验收以重载后的实际内容为证据。普通页面的 localStorage 不可用时，官方模块会回退内存，游戏应保留这一实际限制。

默认可通过官方 `web/src/emscripten.js` 的 `gizlet_input_v1` 链接桥接获得按钮、短按、摇杆和扳机；其布局为 `u32 buttons, presses; f32 sticks[4], raw[4], triggers[2]; u32 keyboard_is_gamepad`。生命周期与 storage 仍需项目平台函数接入，不修改上游模块。

## 字体的实际发现

最初选择系统 `DroidSansFallbackFull.ttf` 时，中文能显示，但拉丁字母和数字缺失；截图检查发现后已替换。正式集成应使用覆盖中英文的字体。

探针最终使用系统 `/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc` 的 SC face（`--font-number=2`），以 `fonttools` 根据源文本制作约 20 KiB 的 OTF 子集。许可依据 `/usr/share/doc/fonts-noto-cjk/copyright` 的 SIL OFL；正式项目应保留完整 OFL 通知、原始来源和生成参数，并依据全部运行时文案生成字符集。SDK 支持 OTF/TTF/TTC，但输出路径应与实际格式一致。实际图像确认中文、`Web`、`A` 和计数 `1` 均可见。

## 实际验证与证据

探针源码、页面、测试与原始输出保存在 `/home/jark006/.cache/energy-island-tools/probe/`，未作为游戏资产或提交内容：

| 场景 | 执行与结果 |
| --- | --- |
| 普通页面 | Chromium 打开 probe，官方 K→A 增加计数；刷新后恢复为 1；通过 |
| 隔离页面 | iframe `sandbox="allow-scripts"`，页面另带 CSP `sandbox allow-scripts`，没有 allow-same-origin；localStorage 访问实际被拒绝；通过 |
| 宿主输入 | 宿主使用官方 `connectFrame`；K→A 将初始 4 增为 5；通过 |
| 宿主存档 | 官方 storage 消息到达宿主 map；重建 iframe 后从宿主恢复为 5；通过 |
| 失焦/隐藏 | 宿主模拟 hidden 后 guest.active 为 false；继续按 K 不增加计数；通过 |
| 真实浏览器渲染 | `standalone.png`、`hosted.png` 经视觉检查，3D 与中英文显示成立 |
| JavaScript 错误 | `pageerror` 收集结果为空；通过 |

最终命令：

```sh
/home/jark006/.cache/energy-island-tools/venv/bin/python \
    /home/jark006/.cache/energy-island-tools/probe/test.py
```

集成时归档 [原始结果](evidence/web-probe.json) 与 [隔离页面截图](evidence/web-probe-hosted.png)。主 Agent 实际查看截图，确认中文、拉丁、计数和 3D 三角形可见。

最终结果：`standalone_input_save_reload=true`、`hosted_input_save_reload_isolation_pause=true`、`errors=[]`，原始 JSON 为 `probe/results.json`。这些结果证明 Web 可行性路径具有实际基础；尚未验证正式游戏、音频解锁、完整内容、所有布局与游戏存档故障策略。

## 复现工具构建

```sh
# 仅当前命令增加工具 PATH，不改用户 shell 配置。
PATH=/home/jark006/.cache/energy-island-tools/emsdk/upstream/emscripten:$PATH \
    make -C /home/jark006/.cache/energy-island-tools/raylib/src -j4 \
    PLATFORM=PLATFORM_WEB GRAPHICS=GRAPHICS_API_OPENGL_ES3 \
    RAYLIB_RELEASE_PATH=/home/jark006/.cache/energy-island-tools/raylib-web
```

重新下载浏览器时使用：

```sh
PLAYWRIGHT_HOST_PLATFORM_OVERRIDE=ubuntu24.04-x64 \
PLAYWRIGHT_BROWSERS_PATH=/home/jark006/.cache/energy-island-tools/browsers \
    /home/jark006/.cache/energy-island-tools/venv/bin/python \
    -m playwright install chromium --only-shell
```

后续 P06 需要由主 Agent 分配 Web 维护者，使此工具链用于真实游戏契约与回归；不能将本探针提升为 G06/G07 完成证据。
