#pragma once

#include "gizlet/color.hpp"
#include "gizlet/math3d.hpp"
#include "gizlet/render_target.hpp"

#include <raylib.h>

#include <cstddef>
#include <memory>
#include <span>

namespace gizlet {

/* 单个平面着色顶点：位置、法线、颜色（0..1）。每面使用独立顶点以保持法线恒定。 */
struct Vertex3d {
    float x;
    float y;
    float z;
    float nx;
    float ny;
    float nz;
    float r;
    float g;
    float b;
};

enum class Blend {
    Opaque,
    Alpha,
    Additive
};

class Mesh3d {
public:
    Mesh3d() = default;
    ~Mesh3d();
    Mesh3d(Mesh3d &&other) noexcept;
    Mesh3d &operator=(Mesh3d &&other) noexcept;
    Mesh3d(const Mesh3d &) = delete;
    Mesh3d &operator=(const Mesh3d &) = delete;

    bool valid() const { return valid_; }
    void reset();

private:
    friend class Render3d;
    Mesh mesh_{};
    bool valid_{};
};

/* 基于 raylib Mesh/Shader 的轻量 3D 前向渲染器：平面着色、方向光、雾、混合模式、
 * 流式三角形（粒子/公告板）与离屏 RenderTarget。
 *
 * 每帧流程（BeginDrawing 已由 GameLoop 开启）：
 *   r3d.begin_target(target, camera, light);
 *   r3d.clear(color);
 *   r3d.draw_mesh(mesh, model, tint);
 *   r3d.end();
 *   gfx.begin(); ... gfx.draw_target(target, ...); gfx.end();
 * 窗口直绘时使用 begin(camera, light) / end()，之后同样可接 Gfx 绘制 HUD。 */
class Render3d {
public:
    Render3d();
    ~Render3d();
    Render3d(const Render3d &) = delete;
    Render3d &operator=(const Render3d &) = delete;

    bool init();
    void shutdown();
    bool ready() const;

    RenderTargetPtr create_target(int width, int height, bool linear = true);

    void begin(const Camera3D &camera, Vec3 light_direction = {0.35f, 0.85f, 0.4f});
    void begin_target(const RenderTarget *target, const Camera3D &camera,
                      Vec3 light_direction = {0.35f, 0.85f, 0.4f});
    void end();
    void clear(Color color);

    /* end <= start 时关闭雾效。 */
    void set_fog(Color color, float start, float end);
    void set_blend(Blend blend);

    bool upload_mesh(std::span<const Vertex3d> vertices, Mesh3d &mesh);
    void free_mesh(Mesh3d *mesh);
    void draw_mesh(const Mesh3d &mesh, const Mat4 &model, Color tint = WHITE);
    void draw_mesh(const Mesh3d &mesh, const Matrix &model, Color tint = WHITE);
    /* 提交一次性三角形列表（例如粒子和闪电）；lit=false 时忽略法线。 */
    void draw_triangles(std::span<const Vertex3d> vertices, const Mat4 &model, Color tint,
                        bool lit = true);

    int draw_calls() const;
    static Camera3D make_camera(Vector3 position, Vector3 target, float fov_y = 60.0f);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace gizlet
