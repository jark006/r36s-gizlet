# 第三方依赖

## raylib 6.0

- 上游：<https://github.com/raysan5/raylib>，标签 `6.0`（zlib 许可，见 `raylib/LICENSE`）。
- `raylib/raylib.h`、`raylib/rlgl.h`、`raylib/raymath.h`：来自官方 6.0 发布包 / 源码。
- `raylib/lib/libraylib.so.600`：官方 `raylib-6.0_Linux_arm64.tar.gz` 中的 `libraylib.so.600`（SONAME `libraylib.so.600`），仅在交叉链接时使用；设备上由 Gizlet Runtime 1 的 `gizlet-run` 加载 Runtime 自带的同名库（DRM + OpenGL ES 3.0）。
- `raylib/host/lib/libraylib.so.600`：官方 `raylib-6.0_linux_amd64.tar.gz` 中的 `libraylib.so.6.0.0` 重命名后用于主机测试与桌面开发原型；许可见 `raylib/LICENSE.host`。

## gizlet/device-input v2.1.0

- 上游：<https://github.com/gizlet/device-input>，提交 `fa2b362`（标签 `v2.1.0`，MIT，见 `device-input/LICENSE`）。
- 收录 `rust/src/`、`rust/include/gizlet_device_input.h`、`spec/*.json`、`Cargo.toml`、`Cargo.lock` 与 README，保持上游内容。
- SDK 通过其 C ABI（`capi`，设备构建另加 `evdev`）链接。首次运行 `sdk/scripts/build.sh` 时会调用 `cargo rustc` 生成静态库到 `sdk/build/third_party/device-input/`，不提交编译产物。
- 升级时需同步更新 `REVISION` 文件并运行 `./scripts/test.sh`，确认 `tests/core_test.cpp` 中的映射规则用例通过。
