#include "gizlet/display.hpp"

#include "gizlet/clock.hpp"

#include "rlgl.h"

#include <algorithm>
#include <filesystem>
#include <string>

namespace gizlet {

struct Display::Impl {
    bool open{};
    DisplayConfig config{};
    rlRenderBatch batch{};
    bool batch_active{};
};

Display::Display()
    : impl_(std::make_unique<Impl>())
{
}

Display::~Display()
{
    close();
}

bool Display::open(const DisplayConfig &config)
{
    if (impl_ == nullptr) {
        return false;
    }
    if (impl_->open) {
        close();
    }
    impl_->config = config;

    int width = config.width;
    int height = config.height;
#if defined(GIZLET_DEVICE_BUILD)
    // Gizlet OS 的 DRM 平台使用 0×0 打开面板原生尺寸。
    if (width <= 0 || height <= 0) {
        width = 0;
        height = 0;
    }
    const bool device = true;
#else
    const bool device = false;
    if (width <= 0 || height <= 0) {
        const RunOptions options = run_options();
        width = options.window_width > 0 ? options.window_width : 640;
        height = options.window_height > 0 ? options.window_height : 480;
    }
#endif

    SetTraceLogLevel(LOG_WARNING);
    unsigned int flags = 0;
    if (config.vsync) {
        flags |= FLAG_VSYNC_HINT;
    }
    if (!device) {
        if (config.resizable) {
            flags |= FLAG_WINDOW_RESIZABLE;
        }
        if (config.high_dpi) {
            flags |= FLAG_WINDOW_HIGHDPI;
        }
        if (config.msaa) {
            flags |= FLAG_MSAA_4X_HINT;
        }
    }
    if (config.hidden) {
        flags |= FLAG_WINDOW_HIDDEN;
    }
    SetConfigFlags(flags);
    InitWindow(width, height, config.title != nullptr ? config.title : "Gizlet");
    if (!IsWindowReady()) {
        return false;
    }
    impl_->open = true;

    if (!device && config.resizable) {
        SetWindowMinSize(320, 240);
    }
    SetExitKey(KEY_ESCAPE);
    SetTargetFPS(config.target_fps > 0 ? config.target_fps : 60);

    int buffers = config.render_batch_buffers;
    if (buffers < 0) {
        buffers = device ? 48 : 0;
    }
    if (buffers > 0) {
        impl_->batch = rlLoadRenderBatch(buffers, 1024);
        if (impl_->batch.vertexBuffer != nullptr) {
            rlSetRenderBatchActive(&impl_->batch);
            impl_->batch_active = true;
        }
    }
    return true;
}

void Display::close()
{
    if (impl_ == nullptr || !impl_->open) {
        return;
    }
    if (impl_->batch_active) {
        rlSetRenderBatchActive(nullptr);
        rlUnloadRenderBatch(impl_->batch);
        impl_->batch_active = false;
    }
    impl_->open = false;
#if !defined(GIZLET_DEVICE_BUILD)
    CloseWindow();
#endif
    // Gizlet Runtime 1 的 raylib 6.0 在 DRM 清理阶段调用 CloseWindow 可能触发 SIGBUS，
    // 设备构建不调用 CloseWindow，从 main 返回后由进程退出释放 DRM master。
}

bool Display::is_open() const
{
    return impl_ != nullptr && impl_->open;
}

bool Display::ready() const
{
    return impl_ != nullptr && impl_->open && IsWindowReady();
}

bool Display::should_close() const
{
    return impl_ == nullptr || !impl_->open || WindowShouldClose();
}

bool Display::focused() const
{
    return impl_ != nullptr && impl_->open && IsWindowFocused();
}

bool Display::hidden() const
{
    return impl_ != nullptr && impl_->open && IsWindowHidden();
}

int Display::width() const
{
    return impl_ != nullptr && impl_->open ? GetScreenWidth() : 0;
}

int Display::height() const
{
    return impl_ != nullptr && impl_->open ? GetScreenHeight() : 0;
}

int Display::render_width() const
{
    return impl_ != nullptr && impl_->open ? GetRenderWidth() : 0;
}

int Display::render_height() const
{
    return impl_ != nullptr && impl_->open ? GetRenderHeight() : 0;
}

float Display::dpi_scale() const
{
    if (impl_ == nullptr || !impl_->open) {
        return 1.0f;
    }
    return std::max(GetWindowScaleDPI().x, 1.0f);
}

double Display::time() const
{
    return impl_ != nullptr && impl_->open ? GetTime() : 0.0;
}

void Display::begin_frame()
{
    BeginDrawing();
}

void Display::end_frame()
{
    EndDrawing();
}

bool Display::screenshot(const char *path) const
{
    if (impl_ == nullptr || !impl_->open || path == nullptr || *path == '\0') {
        return false;
    }
    Image image = LoadImageFromScreen();
    if (image.data == nullptr) {
        return false;
    }
    std::filesystem::path target{path};
    if (!target.is_absolute()) {
        std::error_code error;
        const auto absolute = std::filesystem::absolute(target, error);
        if (!error) {
            target = absolute;
        }
    }
    const std::string filename = target.string();
    const bool ok = ExportImage(image, filename.c_str());
    UnloadImage(image);
    return ok;
}

} // namespace gizlet
