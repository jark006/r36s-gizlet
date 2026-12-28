#include "scene.hpp"

#include "gizlet/env.hpp"

#include <cmath>
#include <cstdio>

namespace bench {

bool Scene::init(int width, int height, bool limit)
{
    if (!renderer_.init() || !resize(width, height))
    {
        return false;
    }
    for (int load = 0; load < kLoadCount; ++load)
    {
        if (limit && load != kLoadCount - 1)
        {
            continue;
        }
        auto geometry = make_geometry(load);
        auto &scene = loads_[static_cast<std::size_t>(load)];
        if ((load == 0 || limit) && (!renderer_.upload_mesh(geometry.cube, cube_) ||
                          !renderer_.upload_mesh(geometry.ground, ground_)))
        {
            return false;
        }
        if (!renderer_.upload_mesh(geometry.cubes, scene.cubes) ||
            !renderer_.upload_mesh(geometry.spheres, scene.spheres))
        {
            return false;
        }
        scene.objects = std::move(geometry.objects);
    }
    return true;
}

bool Scene::set_limit_load(double density)
{
    loads_.back().cubes.reset();
    const auto telemetry = read_telemetry();
    // 暂存顶点、raylib CPU 数组和 GPU 缓冲的峰值，加上 128 MiB 余量。
    const auto needed_bytes = static_cast<std::size_t>(limit_triangle_count(density)) * 3 * 92 +
                              128 * 1024 * 1024;
    if (telemetry.available_kb > 0 && needed_bytes > static_cast<std::size_t>(telemetry.available_kb) * 1024)
    {
        std::fprintf(stderr, "本档内存预算不足：需要约 %zu MiB，可用 %d MiB\n",
                     needed_bytes / 1024 / 1024, telemetry.available_kb / 1024);
        return false;
    }
    auto geometry = make_limit_geometry(density);
    return renderer_.upload_mesh(geometry.cubes, loads_.back().cubes);
}

bool Scene::resize(int width, int height)
{
    if (width == width_ && height == height_)
    {
        return true;
    }
    auto target = renderer_.create_target(width, height, true);
    if (target == nullptr)
    {
        return false;
    }
    target_ = std::move(target);
    width_ = width;
    height_ = height;
    return true;
}

void Scene::draw(gizlet::Gfx &gfx, const Hud &hud, double camera_time, float yaw, float elevation)
{
    const bool chinese = gizlet::prefer_chinese();
    const auto &load = loads_[static_cast<std::size_t>(hud.load)];
    const float angle = 0.72f + static_cast<float>(camera_time) * 0.22f + yaw;
    const Camera3D camera = gizlet::Render3d::make_camera(
        {29.0f * std::cos(angle), elevation, 29.0f * std::sin(angle)}, {0.0f, 0.7f, 0.0f}, 58.0f);
    const Color background = gizlet::rgb(0x0e1c2b);
    renderer_.begin_target(target_.get(), camera, {0.45f, 0.85f, 0.35f});
    renderer_.clear(background);
    renderer_.set_fog(background, 35.0f, 65.0f);
    renderer_.set_blend(gizlet::Blend::Opaque);
    renderer_.draw_mesh(ground_, gizlet::Mat4::identity());
    if (hud.individual)
    {
        for (const auto &object : load.objects)
        {
            renderer_.draw_mesh(cube_, object.model, object.color);
        }
    }
    else
    {
        renderer_.draw_mesh(load.cubes, gizlet::Mat4::identity());
    }
    renderer_.draw_mesh(load.spheres, gizlet::Mat4::identity());
    renderer_.set_blend(gizlet::Blend::Alpha);
    renderer_.end();

    gfx.begin();
    gfx.clear(background);
    gfx.letterbox(BLACK);
    // 场景保持原生画面比例；HUD 使用 640×480 逻辑坐标。
    gfx.draw_target(target_.get(), -gfx.view().offset_x / gfx.view().zoom,
                    -gfx.view().offset_y / gfx.view().zoom,
                    static_cast<float>(gfx.view().screen_width) / gfx.view().zoom,
                    static_cast<float>(gfx.view().screen_height) / gfx.view().zoom);
    gfx.rect(12, 12, 616, 88, gizlet::rgba(4, 12, 20, 225));
    const Color accent = gizlet::rgb(0x42c8d6);
    gfx.text(24, 20, 1.3f, WHITE, hud.limit ? (chinese ? "合批性能极限" : "BATCH LIMIT")
                                          : (chinese ? "3D 性能测试" : "3D BENCH"), gizlet::FontWeight::Bold);
    char line[160];
    std::snprintf(line, sizeof(line), "%5.1f FPS  %5.1f ms", hud.fps, hud.milliseconds);
    if (hud.summary)
    {
        std::snprintf(line, sizeof(line), "%s", hud.completion_label != nullptr ? hud.completion_label
                                                                               : (chinese ? "测试完成" : "Complete"));
    }
    gfx.text_right(614, 23, 1.15f, accent, line, gizlet::FontWeight::Bold);
    std::snprintf(line, sizeof(line), chinese ? "档位 %d   %s   %d 三角形   %d 次绘制"
                                             : "Load %d   %s   %d tris   %d draws",
                  hud.load + 1, hud.individual ? (chinese ? "逐物体" : "Individual")
                                               : (chinese ? "合批" : "Batched"),
                  hud.triangles > 0 ? hud.triangles : triangle_count(hud.load), renderer_.draw_calls());
    gfx.text(24, 62, 0.9f, gizlet::rgb(0xc2d3e5), line);

    if (hud.summary && hud.results != nullptr)
    {
        gfx.rect(28, 112, 584, 300, gizlet::rgba(4, 12, 20, 238));
        gfx.text(44, 122, 1.05f, accent, hud.completion_label != nullptr ? hud.completion_label
                                                                     : (chinese ? "测试完成" : "Benchmark complete"),
                  gizlet::FontWeight::Bold);
        const Color muted = gizlet::rgb(0x93acc6);
        gfx.text(44, 153, 0.8f, muted, hud.limit ? (chinese ? "提交三角形" : "Triangles")
                                               : (chinese ? "档位 / 模式" : "Load / Mode"));
        gfx.text_right(332, 153, 0.8f, muted, chinese ? "平均 FPS" : "Avg FPS");
        gfx.text_right(448, 153, 0.8f, muted, "1% low");
        gfx.text_right(584, 153, 0.8f, muted, "P95 ms");
        for (std::size_t index = 0; index < hud.results->size(); ++index)
        {
            const auto &result = (*hud.results)[index];
            std::snprintf(line, sizeof(line), "%d  %-10s", result.load + 1,
                          result.individual ? (chinese ? "逐物体" : "Individual")
                                             : (chinese ? "合批" : "Batched"));
            if (hud.limit)
            {
                std::snprintf(line, sizeof(line), "%d", result.triangles);
            }
            const float y = 178.0f + static_cast<float>(index) * 25.0f;
            gfx.text(44, y, 0.85f, WHITE, line);
            std::snprintf(line, sizeof(line), "%.1f", result.stats.fps);
            gfx.text_right(332, y, 0.85f, accent, line);
            std::snprintf(line, sizeof(line), "%.1f", result.stats.low_fps);
            gfx.text_right(448, y, 0.85f, WHITE, line);
            std::snprintf(line, sizeof(line), "%.1f", result.stats.p95_ms);
            gfx.text_right(584, y, 0.85f, WHITE, line);
        }
        gfx.text(44, 384, 0.8f, gizlet::rgb(0x93acc6), hud.limit && hud.saved
                  ? (chinese ? "结果已保存到 limit-results.json" : "Saved to limit-results.json") : hud.saved
                  ? (chinese ? "结果已保存到 results.json" : "Saved to results.json")
                  : (chinese ? "结果保存失败，请查看日志" : "Save failed; check log"));
    }
    if (hud.running)
    {
        gfx.rect(12, 420, 616, 48, gizlet::rgba(4, 12, 20, 225));
        gfx.rect(12, 464, static_cast<float>(616.0 * hud.progress), 4, accent);
        std::snprintf(line, sizeof(line), chinese ? "%s   %d / %d   %s 取消   FN 退出"
                                                 : "%s   %d / %d   %s cancel   FN exit",
                      hud.warming ? (chinese ? "预热中" : "Warming up")
                                  : (chinese ? "测量中" : "Measuring"),
                      hud.limit ? hud.stage + 1 : hud.load * 2 + (hud.individual ? 2 : 1),
                      hud.stage_count, hud.back_label);
        gfx.text(24, 430, 0.9f, WHITE, line);
    }
    else
    {
        gfx.rect(12, 420, 616, 48, gizlet::rgba(4, 12, 20, 225));
        std::snprintf(line, sizeof(line), chinese ? "%s 重测  %s 预览  L/R 负载  X 模式  Y 截图  FN 退出"
                                                 : "%s test  %s preview  L/R load  X mode  Y shot  FN exit",
                      hud.confirm_label, hud.back_label);
        if (hud.limit)
        {
            std::snprintf(line, sizeof(line), chinese ? "%s 重测  Y 截图  FN 退出"
                                                     : "%s test  Y shot  FN exit", hud.confirm_label);
        }
        gfx.text(24, 430, 0.8f, WHITE, line);
    }
    gfx.end();
}

} // namespace bench
