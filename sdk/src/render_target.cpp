#include "gizlet/render_target.hpp"

namespace gizlet {

void RenderTarget::release()
{
    if (handle.id != 0 || handle.texture.id != 0) {
        UnloadRenderTexture(handle);
    }
    handle = {};
    width = 0;
    height = 0;
}

RenderTarget::~RenderTarget()
{
    release();
}

void RenderTargetDeleter::operator()(RenderTarget *target) const
{
    delete target;
}

RenderTargetPtr create_render_target(int width, int height, bool linear)
{
    if (width <= 0 || height <= 0) {
        return nullptr;
    }
    auto target = std::make_unique<RenderTarget>();
    target->handle = LoadRenderTexture(width, height);
    if (target->handle.id == 0 || target->handle.texture.id == 0) {
        return nullptr;
    }
    target->width = width;
    target->height = height;
    SetTextureFilter(target->handle.texture,
                     linear ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_POINT);
    SetTextureWrap(target->handle.texture, TEXTURE_WRAP_CLAMP);
    return RenderTargetPtr{target.release(), RenderTargetDeleter{}};
}

void free_render_target(RenderTarget *target)
{
    delete target;
}

} // namespace gizlet
