#pragma once

#include <raylib.h>

#include <memory>

namespace gizlet {

struct DisplayConfig {
    const char *title = "Gizlet";
    /* 0 表示自动：Gizlet OS 上使用屏幕原生尺寸，桌面使用 640×480 或 GIZLET_SDK_WINDOW。 */
    int width{};
    int height{};
    bool resizable{true};
    bool high_dpi{true};
    bool msaa{};
    bool vsync{true};
    bool hidden{};
    int target_fps{60};
    /* 0 关闭；-1 自动（Gizlet OS 上 48 个 1024 顶点批次缓冲，缓解 Panfrost 卡顿）。 */
    int render_batch_buffers{-1};
};

/* raylib 窗口与帧边界封装。
 * 注意：Gizlet Runtime 1 的 raylib 6.0 在 DRM 清理阶段调用 CloseWindow 可能触发 SIGBUS，
 * 因此 GIZLET_DEVICE_BUILD 下 close() 不调用 CloseWindow，由进程退出释放 DRM master。 */
class Display {
public:
    Display();
    ~Display();
    Display(const Display &) = delete;
    Display &operator=(const Display &) = delete;

    bool open(const DisplayConfig &config = {});
    void close();

    bool is_open() const;
    bool ready() const;
    bool should_close() const;
    bool focused() const;
    bool hidden() const;
    int width() const;
    int height() const;
    int render_width() const;
    int render_height() const;
    float dpi_scale() const;
    double time() const;

    /* 与 raylib 的 BeginDrawing/EndDrawing 对应；GameLoop 自动配对调用。 */
    void begin_frame();
    void end_frame();

    /* 在帧内、EndDrawing 之前调用；使用 LoadImageFromScreen + ExportImage，
     * 避免写入只读包目录。路径为相对路径时按当前工作目录解析。 */
    bool screenshot(const char *path) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace gizlet
