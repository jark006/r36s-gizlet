#pragma once

#include <raylib.h>

#include <memory>

namespace gizlet {

class RenderTarget;
struct RenderTargetDeleter;
using RenderTargetPtr = std::unique_ptr<RenderTarget, RenderTargetDeleter>;

/* 离屏渲染目标（颜色纹理 + 深度缓冲）。在 raylib 上下文有效时创建与销毁。 */
class RenderTarget {
public:
    RenderTarget() = default;
    ~RenderTarget();
    RenderTarget(const RenderTarget &) = delete;
    RenderTarget &operator=(const RenderTarget &) = delete;

    RenderTexture2D handle{};
    int width{};
    int height{};

    bool valid() const
    {
        return handle.id != 0 && handle.texture.id != 0;
    }

private:
    friend class Render3d;
    friend RenderTargetPtr create_render_target(int width, int height, bool linear);
    void release();
};

struct RenderTargetDeleter {
    void operator()(RenderTarget *target) const;
};

RenderTargetPtr create_render_target(int width, int height, bool linear = true);
void free_render_target(RenderTarget *target);

} // namespace gizlet
