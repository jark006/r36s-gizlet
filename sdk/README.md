# Gizlet C++ SDK

面向 Gizlet OS 应用与游戏的 C++23 共享基础组件库，参考旧工作区 `r36s-workspace/runtime/` 的职责划分，在 Gizlet 的运行时契约上重新实现：

- 图形与窗口基于 Gizlet Runtime 1 提供的 **raylib 6.0**（DRM/OpenGL ES 3.0）。
- 手柄、键盘与掌机按键统一通过官方 **`gizlet/device-input`** C ABI 解析，不复制映射规则。
- 字体默认使用 Runtime 的 **Gizlet Sans**（中英文 + Phosphor 图标），支持按需栅格化与图标表。
- 面向 Gizlet OS 的非 root、只读包目录、640×480 至 1024×768 自适应屏幕约定设计。

示例应用见 [`apps/sdk-demo`](../apps/sdk-demo/README.md)，可直接作为新项目的起点。

## 目录结构

| 路径 | 内容 |
| --- | --- |
| `include/gizlet/` | 公共头文件；总入口 `gizlet.hpp` |
| `src/` | 实现；内部文件 `font_store.*` 不对外暴露 |
| `tests/` | 主机测试：`core_test`（纯逻辑）与 `render_test`（真实 raylib 渲染/截图） |
| `scripts/build.sh` | 编译 `build/host/`、`build/aarch64/` 或 `build/web/` 的 `libgizlet-sdk.a` |
| `scripts/test.sh` | 主机测试 + aarch64 交叉编译检查 |
| `third_party/raylib/` | raylib 6.0 头文件、arm64 链接库（2.1 MB）与主机测试用 amd64 库 |
| `third_party/device-input/` | 官方 device-input v2.1.0 源码、C ABI 头文件、spec 与许可证 |

## 构建与测试

主机需要：`g++`（C++23）、Python 3.11+、`aarch64-linux-gnu-g++`（交叉编译）、`cargo`/Rust（首次构建 device-input 静态库；交叉构建先执行 `rustup target add aarch64-unknown-linux-gnu`）。

```sh
cd sdk
./scripts/build.sh host      # build/host/libgizlet-sdk.a
./scripts/build.sh aarch64   # build/aarch64/libgizlet-sdk.a（定义 GIZLET_DEVICE_BUILD）
./scripts/build.sh web       # build/web/libgizlet-sdk.a（需要Emscripten与raylib Web库）
./scripts/test.sh            # 运行 core_test、render_test 与交叉编译检查
```

- 首次构建会调用 `cargo rustc` 为 `third_party/device-input` 生成 C ABI 静态库到 `build/third_party/device-input/`；产物不纳入版本控制。
- `render_test` 需要可用的显示（WSLg 的 `DISPLAY`/`WAYLAND_DISPLAY`）；无显示时会自动跳过，仅运行 `core_test` 与交叉编译。
- `build/aarch64` 链接时使用 `third_party/raylib/lib/libraylib.so.600`（Gizlet Runtime 1 的 raylib 链接桩）；可执行文件在设备上由 `gizlet-run` 加载 Runtime 的 `libraylib.so.600`。

### 在应用项目中链接

```sh
g++ -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror \
    -I sdk/include -isystem sdk/third_party/raylib \
    app.cpp sdk/build/host/libgizlet-sdk.a \
    sdk/build/third_party/device-input/x86_64-unknown-linux-gnu/release/libgizlet_device_input.a \
    -L sdk/third_party/raylib/host/lib -l:libraylib.so.600 \
    -lpthread -ldl -lm
```

aarch64 目标需额外定义 `-DGIZLET_DEVICE_BUILD=1`、使用 `aarch64-linux-gnu-g++`，并静态链接 C++ 运行库（`-static-libstdc++ -static-libgcc`）。完整脚本见 [`apps/sdk-demo/scripts/build.sh`](../apps/sdk-demo/scripts/build.sh)。

## 组件概览

| 头文件 | 组件 | 说明 |
| --- | --- | --- |
| `env.hpp` | 环境与语言 | `env_int/env_flag/env_string`、`language()`（`GIZLET_LANG`，非 `en*` 为中文）、`app_dir()`、`asset_path()` |
| `clock.hpp` | 时钟与运行选项 | `Clock` 平滑 FPS；`RunOptions`/`run_delta`/`run_options()` 读取 `GIZLET_SDK_*` |
| `input.hpp` | 输入 | `InputDevice` 包装官方 device-input；`Button`（A 右/B 下/X 上/Y 左）、`Action`、`InputSample`、震动/LED 能力、A/B 标签 |
| `display.hpp` | 窗口与帧 | raylib 窗口/帧边界、DPI、隐藏状态、截图；设备构建跳过 `CloseWindow` |
| `gfx.hpp` | 2D 图形与字体 | 固定画布（默认 640×480）自动缩放留边；矩形/旋转矩形/圆/线/纹理/离屏目标；Gizlet Sans 文本与图标；`text_width`/`text_bounds` 文本测量 |
| `menu.hpp` | 通用游戏菜单 | `GameMenu` 标题/暂停/结算状态机与确认弹窗，可选“设置”条目（`set_settings_enabled` 后返回 `MenuCommand::Settings`）；`draw_game_menu`/`draw_game_fps` 自适应布局与中英文文案 |
| `game_loop.hpp` | 主循环 | `GameLoop` 管理 BeginDrawing/EndDrawing、输入轮询、固定步长、自动帧数与截图、退出组合键 |
| `save.hpp` | 存档 | `GIZLET_SAVE_DIR` 路径、原子写入、文本与高分记录 |
| `audio.hpp` | 音频 | 音效/流式音乐 RAII、合成音调与噪声、`run_music` 查找背景音乐 |
| `math3d.hpp` | 3D 数学 | `Vec3`、列主序 `Mat4`（透视/观察/平移/旋转/缩放）与 raylib `Matrix` 互转 |
| `render_target.hpp` | 离屏目标 | `RenderTarget` RAII 与 `create_render_target` |
| `render3d.hpp` | 3D 渲染 | raylib Mesh + 自定义平面着色着色器：方向光、雾、混合、流式三角形、离屏目标 |
| `color.hpp` | 颜色工具 | `rgb(0xRRGGBB)`、`rgba`、`fade`、`mix` |

### 推荐使用流程

```cpp
#include "gizlet/gizlet.hpp"

int main()
{
    const auto options = gizlet::run_options();
    gizlet::Display display;
    if (!display.open({.title = "My Gizlet"})) {
        return 1;
    }
    gizlet::Gfx gfx;
    if (!gfx.init()) {
        return 1;
    }
    gizlet::Audio audio;
    const bool audio_ok = options.audio && audio.open();

    gizlet::GameLoop loop(options, display);
    const auto result = loop.run([&](const gizlet::Input &input, const gizlet::Clock &clock,
                                     float delta) {
        gfx.begin();
        gfx.clear(gizlet::rgb(0x0d1117));
        gfx.letterbox(gizlet::rgb(0x000000));
        gfx.text_centered(gfx.width() * 0.5f, 40.0f, 1.6f, WHITE, "你好，Gizlet",
                          gizlet::FontWeight::Bold);
        gfx.rect(40.0f, 120.0f, 80.0f, 40.0f, input.down(gizlet::Button::A)
                                               ? gizlet::rgb(0x3fb950)
                                               : gizlet::rgb(0x1f6feb));
        gfx.end();
        return false;
    });
    return result.screenshot_ok ? 0 : 1;
}
```

`GameLoop` 在每帧回调前后调用 `Display::begin_frame()`/`end_frame()`（即 raylib `BeginDrawing`/`EndDrawing`）。回调内用 `Gfx::begin()`/`end()` 进入和退出 2D 画布；需要 3D 时先执行 `Render3d::begin_target(...)/end()`（或 `begin/end`），随后在 2D 阶段用 `Gfx::draw_target` 合成。

## 关键约定

### 输入

- 由 `gizlet_input_new` 读取 `GIZLET_INPUT_CONFIG`、默认映射与 `GIZLET_SWAP_AB`；不要自己写键位表。
- **Gizlet OS 交叉构建**（`GIZLET_DEVICE_BUILD`）调用 `gizlet_input_read`，经 evdev 读取掌机按键、摇杆与音量/电源键，并沿用官方 2 秒热插拔扫描的 mtime 缓存避免卡顿。
- **主机构建**读取 raylib 键盘与手柄后调用 `gizlet_input_resolve`，规则与设备端一致；有手柄时键盘只作文本输入。
- 语义动作：Confirm=A、Back=B、Pause=Start、Menu=Select、Shoulder=L1/R1、Trigger=L2/R2；退出组合为 `Start + Select` 或 `Start + guide`。方向键 Escape/Tab 等保留键不会被映射。
- 屏幕按键提示请使用 `InputDevice::button_label` 或 `swap_ab()`，保证与玩家设置一致。

### 字体与屏幕

- `Gfx` 默认使用 640×480 逻辑画布，按 `min(屏幕宽/640, 屏幕高/480)` 缩放并居中留黑边（`letterbox`）；窗口/面板尺寸变化时自动重建图集。需要原生坐标布局时把 `GfxConfig::canvas_width/height` 设为 0。
- 字体查找顺序：`GfxConfig` 显式路径 → `$GIZLET_FONT_DIR/GizletSans-{Regular,Bold}.ttf` → `$GIZLET_FONT_PATH` → 包内 `assets/fonts/fallback.ttf` → 宿主系统字体（含 `fc-match`）。`GIZLET_FONT_FILTER=nearest` 可切换最近邻采样。
- TTF/OTF/TTC 均可加载；TTC 会自动抽取第一个字体面。新字符首次绘制时按需栅格化并写入 1024×1024 图集，可用 `preload_text` 在加载画面预热。旧 Runtime 缺少 Gizlet Sans 时，可在包内放 `assets/fonts/fallback.ttf` 或提示用户更新系统。
- 图标：`icon_codepoint(name)` 与 `draw_icon(...)` 读取 `$GIZLET_FONT_DIR/phosphor-icons.json`（或 `GfxConfig::icon_map`）。

### 3D

- `Render3d::begin(camera, light)` / `begin_target(target, camera, light)` 需要先有活动的 raylib 帧（`GameLoop` 已处理）。
- 着色器按运行环境自动选择 `#version 330` 或 `#version 300 es`；旧 GLES 2.0 平台不支持。
- `draw_mesh` 使用上传的 `Vertex3d`（位置/法线/0..1 颜色）；`draw_triangles` 适合粒子/闪电等一次性几何（单次最多 2048 个顶点），`lit=false` 时忽略法线。`set_fog` 在 `end <= start` 时关闭雾效。

### 运行时环境

| 变量 | 来源 | 用途 |
| --- | --- | --- |
| `GIZLET_APP_DIR` | Gizlet OS | 应用包目录；未设置时用当前目录 |
| `GIZLET_SAVE_DIR` | Gizlet OS | 每个档案的存档目录；未设置时退回 `./save` |
| `GIZLET_FONT_DIR` | Gizlet OS | 共享字体与 `phosphor-icons.json` 所在目录 |
| `GIZLET_LANG` | Gizlet OS | `en`/`en-*` 使用英文界面，其余默认中文 |
| `GIZLET_SWAP_AB` | Gizlet OS | `1` 时交换手柄 A/B（映射文件存在时不交换） |
| `GIZLET_INPUT_CONFIG` | 桌面 Launcher | 玩家自定义映射 JSON 路径 |
| `GIZLET_SDK_FRAMES` | SDK | 退出前渲染帧数 |
| `GIZLET_SDK_FIXED_DELTA_MS` | SDK | 固定模拟步长（毫秒） |
| `GIZLET_SDK_AUTOPLAY` | SDK | 自动演示标记 |
| `GIZLET_SDK_AUDIO=0` | SDK | 禁用音频 |
| `GIZLET_SDK_SCREENSHOT` | SDK | 最后一帧截图路径（建议绝对路径） |
| `GIZLET_SDK_DEBUG_STATE` | SDK | 调试场景名，由应用解释 |
| `GIZLET_SDK_WINDOW=WxH` | SDK | 桌面窗口尺寸 |

### Gizlet OS 注意事项

- 应用以专用非 root 用户运行，包目录只读；状态写入 `GIZLET_SAVE_DIR`。截图必须传绝对路径或可写目录，SDK 使用 `LoadImageFromScreen` + `ExportImage`，不会调用写入当前目录的 `TakeScreenshot`。
- Runtime 1 的 raylib 6.0 在 DRM 清理阶段调用 `CloseWindow` 可能触发 SIGBUS；`GIZLET_DEVICE_BUILD` 下 `Display::close()` 不调用 `CloseWindow`，由进程退出释放 DRM master。`Gfx`/`Render3d`/`RenderTarget`/`Music` 仍应在退出前正常析构。
- 屏幕尺寸不固定：默认 640×480 画布可适配 R36S 与 1024×768；原生坐标 UI 请每帧读取 `Display::width()/height()` 或 `Gfx::width()/height()`。
- 后台音频（`background = ["audio"]`）与媒体会话尚未封装；需要时按官方 `gizlet_app.h` 接口补充，并保证 `IsWindowHidden()` 时继续调用 `Music::update()` 与跳过绘制。

## 与 `r36s-workspace/runtime` 的对照

| 旧组件 | 新实现 |
| --- | --- |
| SDL2 窗口/事件/GLES 2.0 批次 | raylib 6.0 窗口、`Camera2D` 画布与即时绘制 |
| SDL 手柄 + 手写键位表 | 官方 `gizlet/device-input` C ABI（evdev / raylib 读取） |
| 自写 stb_truetype 图集 | raylib `LoadFontData` + 增量纹理图集 + Gizlet Sans / 图标表；支持 TTC |
| SDL 回调 16 路混音 | raylib/miniaudio 音效与流式音乐 + 合成音调/噪声 |
| GLES 3D 前向渲染器 | raylib `Mesh`/`Material` + 自定义平面着色着色器（330 / 300 es） |
| `R36S_SAVE_DIR`、原子写入、高分记录 | `GIZLET_SAVE_DIR`、同样的临时文件+fsync+rename 与 12 字节高分格式 |
| 固定 640×480 坐标 | 默认 640×480 逻辑画布自动缩放；支持原生自适应坐标 |
| SDL 性能计数器时钟 | `std::chrono::steady_clock` |
| `GameMenu`/`GameLoop`/`RunOptions` | 同名状态机与循环，环境变量前缀改为 `GIZLET_SDK_*`，文案支持中英文 |

## 第三方依赖与许可

SDK 自有 `include/`、`src/`、`tests/`、`scripts/` 代码使用 [MIT](LICENSE)，版权 `2026 JARK006`；该许可不覆盖 `third_party/`，上游各自条款保持原样。此范围在能源岛 P06 许可整理中明确。

- **raylib 6.0**：zlib 许可，见 `third_party/raylib/LICENSE`；主机测试库来自官方 `raylib-6.0_linux_amd64` 发布包。
- **gizlet/device-input v2.1.0**（提交 `fa2b362`）：MIT，见 `third_party/device-input/LICENSE`。
- 详见 `third_party/README.md`。

## 已知限制

- 已支持WebAssembly静态库与官方guest输入桥接；应用仍须提供官方ready/active/storage宿主适配与自己的Web打包。完整示例及实际隔离宿主验证见 [能源岛](../games/energy-island/README.md)。Windows/macOS原生打包尚未提供，主机开发以Linux（X11/Wayland + OpenGL 3.3）验证。
- 字体图集单页 1024×1024；极端字号或大量字符会清空图集并按需重新栅格化。
- 未封装媒体会话（`GizletMedia*`）、共享下载目录与自定义 Launcher 权限接口，后续可按需扩展。
