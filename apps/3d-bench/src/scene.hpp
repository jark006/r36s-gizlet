#pragma once

#include "benchmark.hpp"
#include "gizlet/gfx.hpp"

namespace bench {

struct Hud
{
    int load{};
    bool individual{};
    bool running{};
    bool warming{};
    bool summary{};
    bool saved{};
    bool limit{};
    int triangles{};
    int stage{};
    int stage_count{8};
    double fps{};
    double milliseconds{};
    double progress{};
    const char *confirm_label{"A"};
    const char *back_label{"B"};
    const char *completion_label{};
    const std::vector<Result> *results{};
};

class Scene
{
public:
    bool init(int width, int height, bool limit = false);
    bool resize(int width, int height);
    bool set_limit_load(double density);
    void draw(gizlet::Gfx &gfx, const Hud &hud, double camera_time, float yaw, float elevation);
    int draw_calls() const { return renderer_.draw_calls(); }
    int width() const { return width_; }
    int height() const { return height_; }

private:
    struct SceneLoad
    {
        gizlet::Mesh3d cubes;
        gizlet::Mesh3d spheres;
        std::vector<Object> objects;
    };

    // GPU 资源在 renderer_ 之前销毁。
    gizlet::Render3d renderer_;
    gizlet::Mesh3d cube_;
    gizlet::Mesh3d ground_;
    std::array<SceneLoad, kLoadCount> loads_;
    gizlet::RenderTargetPtr target_;
    int width_{};
    int height_{};
};

} // namespace bench
