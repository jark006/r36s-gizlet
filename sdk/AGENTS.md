# Gizlet SDK 协作指南

请先阅读 [README.md](README.md)。本目录提供 Gizlet OS 应用与游戏共用的 C++23 基础组件。

## 命令

- `./scripts/build.sh host`：编译主机静态库到 `build/host/libgizlet-sdk.a`。
- `./scripts/build.sh aarch64`：交叉编译到 `build/aarch64/libgizlet-sdk.a`（定义 `GIZLET_DEVICE_BUILD`）。
- `./scripts/test.sh`：运行 `core_test`、`render_test`（需要显示环境）并验证 aarch64 交叉编译。

## 规则

- 公共接口位于 `include/gizlet/`，命名空间 `gizlet`；实现位于 `src/`。C++23、4 空格缩进、大括号另起一行、`PascalCase` 类型、`snake_case` 函数与变量、`k` 前缀常量，保持 `-Wall -Wextra -Wpedantic -Werror`。
- 输入规则必须通过 `third_party/device-input` 的 C ABI 解析，不要在 SDK 或应用中复制键位映射。主机读取 raylib 键盘/手柄后调用 `gizlet_input_resolve`；Gizlet OS 构建调用 `gizlet_input_read`（evdev）。
- FN／guide为系统专用键；默认Quit动作不绑定任何按键或组合，游戏由常规菜单发出退出命令，保留系统失焦／终止处理。
- 公共头文件可包含 `<raylib.h>`；内部实现可使用 `rlgl.h`。新增源文件时同步更新 `scripts/build.sh`，新增行为时补充 `tests/`。
- `GIZLET_DEVICE_BUILD` 下 `Display::close()` 不得调用 raylib 的 `CloseWindow`（Runtime 1 的 raylib 6.0 在 DRM 清理阶段可能触发 SIGBUS）；从 `main` 返回后由进程退出释放 DRM master。
- 截图使用 `LoadImageFromScreen` + `ExportImage`，并允许绝对路径，避免写入只读包目录。
- 修改屏幕、字体、输入、音频、存档等行为后，在主机测试通过的基础上尽量用真机复核；真机由非 root 用户运行，包目录只读，状态写入 `$GIZLET_SAVE_DIR`。
- `third_party/` 中的上游文件保持原样并保留许可证与来源记录；升级 raylib 或 device-input 时同步更新 `third_party/README.md`、主机库与链接库。
- 除非用户明确要求，否则不要提交或推送。
