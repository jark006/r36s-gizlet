#include "scene.hpp"

#include "gizlet/color.hpp"
#include "gizlet/env.hpp"
#include "gizlet/menu.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sdk_demo {
namespace {

gizlet::Vertex3d cube_vertex(float x, float y, float z, float nx, float ny, float nz, float r,
                             float g, float b)
{
    return gizlet::Vertex3d{x, y, z, nx, ny, nz, r, g, b};
}

std::vector<gizlet::Vertex3d> make_cube()
{
    struct Face {
        float nx, ny, nz;
        float p[4][3];
        float r, g, b;
    };
    const float s = 0.5f;
    const Face faces[] = {
        {0, 0, 1, {{-s, -s, s}, {s, -s, s}, {s, s, s}, {-s, s, s}}, 0.95f, 0.35f, 0.30f},
        {0, 0, -1, {{s, -s, -s}, {-s, -s, -s}, {-s, s, -s}, {s, s, -s}}, 0.20f, 0.82f, 0.40f},
        {1, 0, 0, {{s, -s, s}, {s, -s, -s}, {s, s, -s}, {s, s, s}}, 0.28f, 0.50f, 0.95f},
        {-1, 0, 0, {{-s, -s, -s}, {-s, -s, s}, {-s, s, s}, {-s, s, -s}}, 0.95f, 0.82f, 0.28f},
        {0, 1, 0, {{-s, s, s}, {s, s, s}, {s, s, -s}, {-s, s, -s}}, 0.95f, 0.95f, 0.98f},
        {0, -1, 0, {{-s, -s, -s}, {s, -s, -s}, {s, -s, s}, {-s, -s, s}}, 0.55f, 0.32f, 0.85f},
    };
    std::vector<gizlet::Vertex3d> vertices;
    vertices.reserve(36);
    for (const auto &face : faces) {
        for (const int index : {0, 1, 2, 0, 2, 3}) {
            const auto &p = face.p[index];
            vertices.push_back(cube_vertex(p[0], p[1], p[2], face.nx, face.ny, face.nz, face.r,
                                           face.g, face.b));
        }
    }
    return vertices;
}

} // namespace

const LocalizedStrings &strings(bool chinese)
{
    static const LocalizedStrings zh{
        "Gizlet SDK 示例",
        "C++23 · raylib 6 · 官方输入映射",
        "方向键或左摇杆移动方块，收集 5 个目标方块；60 秒内完成。",
        "完成！",
        "时间到",
        "得分 %d / %d",
        "方向键移动  Start 暂停",
        {
            "方向键 / 左摇杆：移动方块",
            "A：确认与收集，B：返回",
            "Start：暂停，Start + Select：退出",
            "目标：60 秒内收集 5 个方块",
        },
    };
    static const LocalizedStrings en{
        "Gizlet SDK Demo",
        "C++23 · raylib 6 · official input mapping",
        "Move the cube with the D-pad or left stick and collect 5 targets within 60 seconds.",
        "Cleared!",
        "Time is up",
        "Score %d / %d",
        "D-pad: Move  Start: Pause",
        {
            "D-pad / left stick: move the cube",
            "A: confirm and collect, B: back",
            "Start: pause, Start + Select: quit",
            "Goal: collect 5 targets in 60 seconds",
        },
    };
    return chinese ? zh : en;
}

bool Scene::init()
{
    if (!renderer_.init()) {
        return false;
    }
    const auto vertices = make_cube();
    if (!renderer_.upload_mesh(vertices, cube_)) {
        return false;
    }
    target_ = renderer_.create_target(640, 480, true);
    if (target_ == nullptr) {
        return false;
    }
    stream_.reserve(2048);
    return true;
}

void Scene::shutdown()
{
    cube_.reset();
    target_.reset();
    renderer_.shutdown();
}

void Scene::draw(Game &game, gizlet::Gfx &gfx, const gizlet::GameMenu &menu,
                 const gizlet::Clock &clock, bool show_fps)
{
    const bool chinese = gizlet::prefer_chinese();
    const auto &text = strings(chinese);
    const Camera3D camera = gizlet::Render3d::make_camera({0.0f, 5.4f, 7.2f}, {0.0f, 0.2f, 0.0f}, 55.0f);
    const Color bg3d = gizlet::rgb(0x101822);
    const Color bg2d = gizlet::rgb(0x0b1018);

    // 3D 场景：玩家方块、目标方块与粒子。
    renderer_.begin_target(target_.get(), camera, gizlet::Vec3{0.45f, 0.9f, 0.35f});
    renderer_.clear(bg3d);
    renderer_.set_fog(bg3d, 9.0f, 17.0f);
    renderer_.set_blend(gizlet::Blend::Alpha);

    const float player_x = game.screen == gizlet::GameScreen::Title ? 0.0f : game.player.x;
    const float player_z = game.screen == gizlet::GameScreen::Title ? 0.0f : game.player.z;
    const gizlet::Mat4 player_model = gizlet::Mat4::translation({player_x, 0.48f, player_z}) *
                                      gizlet::Mat4::rotation_y(game.spin) *
                                      gizlet::Mat4::scale(0.86f, 0.86f, 0.86f);
    renderer_.draw_mesh(cube_, player_model, WHITE);

    const bool show_target = game.screen != gizlet::GameScreen::Title ||
                             menu.dialog() == gizlet::MenuDialog::None;
    if (game.screen == gizlet::GameScreen::Play || game.screen == gizlet::GameScreen::Pause ||
        menu.dialog() == gizlet::MenuDialog::Help) {
        const float hover = 0.62f + std::sin(game.time * 3.5f) * 0.10f;
        const gizlet::Mat4 target_model =
            gizlet::Mat4::translation({game.target.x, hover, game.target.z}) *
            gizlet::Mat4::rotation_y(-game.spin * 1.4f) *
            gizlet::Mat4::scale(0.62f, 0.62f, 0.62f);
        renderer_.draw_mesh(cube_, target_model, gizlet::rgba(255, 235, 130, 255));
    } else if (show_target) {
        const float hover = 1.2f + std::sin(game.time * 2.0f) * 0.15f;
        const gizlet::Mat4 title_model =
            gizlet::Mat4::translation({2.2f, hover, 1.5f}) *
            gizlet::Mat4::rotation_y(-game.spin) *
            gizlet::Mat4::scale(0.55f, 0.55f, 0.55f);
        renderer_.draw_mesh(cube_, title_model, gizlet::rgba(255, 235, 130, 255));
    }

    if (game.particle_count > 0) {
        stream_.clear();
        const gizlet::Vec3 right{1.0f, 0.0f, 0.0f};
        const gizlet::Vec3 up{0.0f, 0.72f, 0.69f};
        for (int i = 0; i < game.particle_count; ++i) {
            const Particle &p = game.particles[static_cast<std::size_t>(i)];
            const float fade = std::clamp(p.life / p.max_life, 0.0f, 1.0f);
            const float size = 0.06f + 0.08f * fade;
            const float r = p.r * fade;
            const float g = p.g * fade;
            const float b = p.b * fade;
            const auto push = [&](float rx, float ry) {
                stream_.push_back(cube_vertex(p.x + right.x * rx * size + up.x * ry * size,
                                              p.y + up.y * ry * size,
                                              p.z + up.z * ry * size, 0.0f, 0.0f, 1.0f, r, g, b));
            };
            push(0.0f, 1.0f);
            push(-1.0f, -1.0f);
            push(1.0f, -1.0f);
        }
        renderer_.set_blend(gizlet::Blend::Additive);
        renderer_.draw_triangles(stream_, gizlet::Mat4::identity(), WHITE, false);
        renderer_.set_blend(gizlet::Blend::Alpha);
    }
    renderer_.end();

    // 2D HUD 与菜单。
    gfx.begin();
    gfx.clear(bg2d);
    gfx.letterbox(gizlet::rgb(0x000000));
    gfx.draw_target(target_.get(), 0.0f, 0.0f, 640.0f, 480.0f);

    if (game.screen == gizlet::GameScreen::Title) {
        gfx.rect(0.0f, 0.0f, 640.0f, 480.0f, gizlet::rgba(4, 8, 14, 120));
        gfx.text_centered(320.0f, 46.0f, 2.2f, gizlet::rgba(240, 246, 252, 255), text.title,
                          gizlet::FontWeight::Bold);
        gfx.text_centered(320.0f, 100.0f, 0.9f, gizlet::rgba(160, 178, 200, 255), text.subtitle);
        gizlet::MenuCopy copy{};
        copy.title = text.title;
        copy.goal = text.goal;
        copy.result_title = text.result_win;
        copy.help = text.help;
        gizlet::draw_game_menu(gfx, game.screen, menu, copy, gizlet::rgb(0x1f6feb), "");
    } else {
        gfx.rect(12.0f, 10.0f, 248.0f, 36.0f, gizlet::rgba(8, 13, 21, 210));
        gfx.text(22.0f, 14.0f, 0.95f, gizlet::rgba(230, 238, 248, 255), "SCORE");
        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "%d / %d", game.score, Game::kGoal);
        gfx.text(108.0f, 14.0f, 0.95f, gizlet::rgba(255, 220, 110, 255), buffer,
                 gizlet::FontWeight::Bold);

        gfx.rect(390.0f, 10.0f, 238.0f, 36.0f, gizlet::rgba(8, 13, 21, 210));
        std::snprintf(buffer, sizeof(buffer), chinese ? "最高 %d" : "BEST %d", game.best);
        gfx.text(400.0f, 14.0f, 0.95f, gizlet::rgba(90, 210, 140, 255), buffer);
        std::snprintf(buffer, sizeof(buffer), "%04.1f s", game.time_left);
        gfx.text_right(618.0f, 14.0f, 0.95f, gizlet::rgba(230, 238, 248, 255), buffer);

        gfx.text_centered(320.0f, 444.0f, 0.85f, gizlet::rgba(190, 204, 222, 255), text.hud_hint);
        if (game.screen == gizlet::GameScreen::Pause || game.screen == gizlet::GameScreen::Over) {
            std::snprintf(buffer, sizeof(buffer), chinese ? "得分 %d / %d" : "Score %d / %d",
                          game.score, Game::kGoal);
            gizlet::MenuCopy copy{};
            copy.title = text.title;
            copy.goal = text.goal;
            copy.result_title = game.victory ? text.result_win : text.result_lose;
            copy.help = text.help;
            gizlet::draw_game_menu(gfx, game.screen, menu, copy, gizlet::rgb(0x1f6feb), buffer);
        }
    }
    if (show_fps) {
        gizlet::draw_game_fps(gfx, clock, WHITE);
    }
    gfx.end();
}

} // namespace sdk_demo
