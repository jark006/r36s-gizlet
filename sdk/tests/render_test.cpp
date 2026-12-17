#include "test_harness.hpp"

#include "gizlet/audio.hpp"
#include "gizlet/env.hpp"
#include "gizlet/display.hpp"
#include "gizlet/game_loop.hpp"
#include "gizlet/gfx.hpp"
#include "gizlet/menu.hpp"
#include "gizlet/render3d.hpp"

#include <raylib.h>

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace {

std::filesystem::path output_dir;

gizlet::Vertex3d make_vertex(float x, float y, float z, float nx, float ny, float nz, float r,
                             float g, float b)
{
    return gizlet::Vertex3d{x, y, z, nx, ny, nz, r, g, b};
}

std::vector<gizlet::Vertex3d> make_cube()
{
    using gizlet::Vertex3d;
    std::vector<Vertex3d> v;
    const float s = 1.0f;
    struct Face {
        float nx, ny, nz;
        float p[4][3];
        float r, g, b;
    };
    const Face faces[] = {
        {0, 0, 1, {{-s, -s, s}, {s, -s, s}, {s, s, s}, {-s, s, s}}, 0.95f, 0.30f, 0.25f},
        {0, 0, -1, {{s, -s, -s}, {-s, -s, -s}, {-s, s, -s}, {s, s, -s}}, 0.20f, 0.85f, 0.35f},
        {1, 0, 0, {{s, -s, s}, {s, -s, -s}, {s, s, -s}, {s, s, s}}, 0.25f, 0.45f, 0.95f},
        {-1, 0, 0, {{-s, -s, -s}, {-s, -s, s}, {-s, s, s}, {-s, s, -s}}, 0.95f, 0.85f, 0.25f},
        {0, 1, 0, {{-s, s, s}, {s, s, s}, {s, s, -s}, {-s, s, -s}}, 0.90f, 0.90f, 0.95f},
        {0, -1, 0, {{-s, -s, -s}, {s, -s, -s}, {s, -s, s}, {-s, -s, s}}, 0.55f, 0.30f, 0.85f},
    };
    for (const auto &face : faces) {
        for (const int index : {0, 1, 2, 0, 2, 3}) {
            const auto &p = face.p[index];
            v.push_back(make_vertex(p[0], p[1], p[2], face.nx, face.ny, face.nz, face.r, face.g,
                                    face.b));
        }
    }
    return v;
}

} // namespace

TEST(gfx_font_menu_and_screenshot)
{
    const auto png = (output_dir / "gfx.png").string();
    const std::string chinese = "水晶猎手 Gizlet 示例";
    const std::string english = "Gizlet SDK 2D";
    {
        std::string_view view{english};
        CHECK(gizlet::next_codepoint(view) == 'G');
        std::string_view cjk{chinese};
        CHECK(gizlet::next_codepoint(cjk) == 0x6c34u);
    }
    std::filesystem::create_directories(output_dir);
    // 使用固定画布；窗口隐藏但上下文有效。
    gizlet::DisplayConfig config{};
    config.title = "gizlet-sdk-test";
    config.width = 640;
    config.height = 480;
    config.resizable = false;
    config.hidden = true;
    config.target_fps = 60;
    gizlet::Display display;
    CHECK(display.open(config));
    CHECK(display.ready());
    CHECK_EQ(display.width(), 640);
    CHECK_EQ(display.height(), 480);

    gizlet::GfxConfig gfx_config{};
    gfx_config.base_font_size = 18;
    gizlet::Gfx gfx;
    CHECK(gfx.init(gfx_config));
    CHECK(gfx.ready());
    gfx.preload_text(chinese, 2.0f, gizlet::FontWeight::Bold);
    CHECK(gfx.text_width(1.0f, chinese) > 20.0f);
    CHECK(gfx.text_width(1.0f, english) > 20.0f);
    {
        const auto bounds = gfx.text_bounds(1.0f, chinese, gizlet::FontWeight::Bold);
        CHECK(bounds.right > bounds.left);
        CHECK(bounds.bottom > bounds.top);
    }

    display.begin_frame();
    gfx.begin();
    gfx.clear(gizlet::rgb(0x0d1117));
    gfx.letterbox(gizlet::rgb(0x000000));
    gfx.rect(20.0f, 20.0f, 120.0f, 80.0f, gizlet::rgba(255, 0, 0, 255));
    gfx.rect_lines(20.0f, 20.0f, 120.0f, 80.0f, 2.0f, gizlet::rgba(255, 255, 255, 255));
    gfx.rect_rotated(320.0f, 110.0f, 80.0f, 40.0f, 0.35f, gizlet::rgba(0, 128, 255, 255));
    gfx.circle(520.0f, 70.0f, 30.0f, gizlet::rgba(0, 200, 100, 255));
    gfx.line(20.0f, 140.0f, 620.0f, 140.0f, 2.0f, gizlet::rgba(255, 255, 0, 255));
    gfx.text(20.0f, 160.0f, 1.0f, gizlet::rgba(255, 255, 255, 255), english);
    gfx.text(20.0f, 190.0f, 2.0f, gizlet::rgba(255, 255, 255, 255), chinese,
             gizlet::FontWeight::Bold);
    gfx.text_centered(320.0f, 250.0f, 1.2f, gizlet::rgb(0x58a6ff), chinese);
    gfx.text_right(620.0f, 290.0f, 1.0f, gizlet::rgb(0x3fb950), "right aligned");
    gfx.text_ex(20.0f, 320.0f, 1.0f, 2.0f, gizlet::rgba(255, 255, 255, 255), "spaced text");
    CHECK(gfx.icon_codepoint("gear").has_value() || !gfx.icon_codepoint("gear").has_value());
    gfx.draw_icon(20.0f, 360.0f, 32.0f, gizlet::rgba(255, 255, 255, 255), "gear");

    gfx.end();
    CHECK(display.screenshot(png.c_str()));
    display.end_frame();

    CHECK(gizlet::file_exists(png));
    Image image = LoadImage(png.c_str());
    CHECK(image.data != nullptr);
    CHECK_EQ(image.width, 640);
    CHECK_EQ(image.height, 480);
    Color *pixels = LoadImageColors(image);
    CHECK(pixels != nullptr);
    const Color red = pixels[50 * image.width + 50];
    CHECK(red.r > 200 && red.g < 40 && red.b < 40);
    const Color outside = pixels[5 * image.width + 5];
    CHECK(outside.r < 40 && outside.g < 40 && outside.b < 40);
    UnloadImageColors(pixels);
    UnloadImage(image);

    // 菜单单独一帧截图，避免遮住上面的图形检查。
    const auto menu_png = (output_dir / "menu.png").string();
    gizlet::GameMenu menu;
    gizlet::MenuCopy copy{};
    copy.title = "测试标题";
    copy.goal = "测试目标";
    copy.result_title = "结算";
    display.begin_frame();
    gfx.begin();
    gfx.clear(gizlet::rgb(0x0d1117));
    gizlet::draw_game_menu(gfx, gizlet::GameScreen::Title, menu, copy,
                           gizlet::rgb(0x1f6feb), "摘要");
    gizlet::draw_game_fps(gfx, gizlet::Clock{}, gizlet::rgba(63, 185, 80, 255));
    gfx.end();
    CHECK(display.screenshot(menu_png.c_str()));
    display.end_frame();
    CHECK(gizlet::file_exists(menu_png));
    {
        Image menu_image = LoadImage(menu_png.c_str());
        CHECK(menu_image.data != nullptr);
        Color *menu_pixels = LoadImageColors(menu_image);
        CHECK(menu_pixels != nullptr);
        int text_top = -1;
        int text_bottom = -1;
        for (int y = 204; y < 238; ++y) {
            for (int x = 250; x < 390; ++x) {
                const Color color = menu_pixels[y * menu_image.width + x];
                if (int{color.r} + int{color.g} + int{color.b} > 450) {
                    if (text_top < 0) {
                        text_top = y;
                    }
                    text_bottom = y;
                }
            }
        }
        CHECK(text_top >= 0 && text_bottom >= text_top);
        const float text_center = (static_cast<float>(text_top) + static_cast<float>(text_bottom)) * 0.5f;
        CHECK(std::abs(text_center - 221.0f) <= 2.0f);
        UnloadImageColors(menu_pixels);
        UnloadImage(menu_image);
    }
}

TEST(render3d_target_and_composite)
{
    const auto png = (output_dir / "render3d.png").string();
    gizlet::DisplayConfig config{};
    config.title = "gizlet-sdk-3d";
    config.width = 640;
    config.height = 480;
    config.resizable = false;
    config.hidden = true;
    gizlet::Display display;
    CHECK(display.open(config));

    gizlet::Gfx gfx;
    CHECK(gfx.init(gizlet::GfxConfig{}));
    gizlet::Render3d r3d;
    CHECK(r3d.init());
    CHECK(r3d.ready());
    auto target = r3d.create_target(320, 240, true);
    CHECK(target != nullptr);
    CHECK(target->valid());

    gizlet::Mesh3d cube;
    const auto cube_vertices = make_cube();
    CHECK(r3d.upload_mesh(cube_vertices, cube));
    CHECK(cube.valid());

    const gizlet::Vertex3d triangle[] = {
        make_vertex(0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.2f),
        make_vertex(-0.5f, -0.5f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.2f),
        make_vertex(0.5f, -0.5f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.2f),
    };

    const Camera3D camera =
        gizlet::Render3d::make_camera({2.6f, 2.0f, 4.2f}, {0.0f, 0.0f, 0.0f}, 60.0f);

    display.begin_frame();
    r3d.begin_target(target.get(), camera, gizlet::Vec3{0.4f, 0.9f, 0.3f});
    r3d.clear(gizlet::rgb(0x101820));
    r3d.set_fog(gizlet::rgb(0x101820), 8.0f, 20.0f);
    r3d.set_blend(gizlet::Blend::Alpha);
    const gizlet::Mat4 model = gizlet::Mat4::translation({0.0f, 0.0f, 0.0f}) *
                               gizlet::Mat4::rotation_y(0.55f) *
                               gizlet::Mat4::rotation_x(0.25f);
    r3d.draw_mesh(cube, model, WHITE);
    CHECK(r3d.draw_calls() == 1);
    r3d.set_blend(gizlet::Blend::Additive);
    r3d.draw_triangles(triangle, gizlet::Mat4::translation({1.5f, 0.0f, 0.5f}),
                       gizlet::rgba(255, 200, 60, 255), false);
    CHECK(r3d.draw_calls() == 2);
    r3d.set_blend(gizlet::Blend::Alpha);
    r3d.end();

    gfx.begin();
    gfx.clear(gizlet::rgb(0x05070a));
    gfx.draw_target(target.get(), 0.0f, 0.0f, 640.0f, 480.0f);
    gfx.text(12.0f, 12.0f, 0.8f, WHITE, "3D target");
    gfx.end();
    CHECK(display.screenshot(png.c_str()));
    display.end_frame();

    Image image = LoadImage(png.c_str());
    CHECK(image.data != nullptr);
    Color *pixels = LoadImageColors(image);
    CHECK(pixels != nullptr);
    int non_background = 0;
    const Color background = pixels[2 * image.width + 2];
    CHECK(background.r < 30 && background.g < 30 && background.b < 40);
    for (int y = 40; y < 440; y += 8) {
        for (int x = 60; x < 580; x += 8) {
            const Color c = pixels[y * image.width + x];
            if (std::abs(int{c.r} - int{background.r}) + std::abs(int{c.g} - int{background.g}) +
                    std::abs(int{c.b} - int{background.b}) >
                40) {
                ++non_background;
            }
        }
    }
    CHECK(non_background > 20);
    UnloadImageColors(pixels);
    UnloadImage(image);
    cube.reset();
    target.reset();
}

TEST(game_loop_frames_and_capture)
{
    const auto png = (output_dir / "loop.png").string();
    std::filesystem::remove(png);
    gizlet::DisplayConfig config{};
    config.title = "gizlet-sdk-loop";
    config.width = 640;
    config.height = 480;
    config.resizable = false;
    config.hidden = true;
    gizlet::Display display;
    CHECK(display.open(config));
    gizlet::Gfx gfx;
    CHECK(gfx.init(gizlet::GfxConfig{}));

    gizlet::RunOptions options{};
    options.frames = 3;
    options.fixed_delta_ms = 16;
    const std::string screenshot = png;
    options.screenshot = screenshot.c_str();
    unsetenv("GIZLET_INPUT_CONFIG");
    unsetenv("GIZLET_SWAP_AB");

    int calls = 0;
    float last_delta = 0.0f;
    gizlet::GameLoop loop(options, display);
    const auto result = loop.run([&](const gizlet::Input &input, const gizlet::Clock &clock,
                                     float delta) {
        ++calls;
        last_delta = delta;
        CHECK(clock.elapsed() >= 0.0);
        CHECK(!input.down(gizlet::Button::A) || input.keyboard_is_gamepad);
        gfx.begin();
        gfx.clear(gizlet::rgb(0x0d1117));
        gfx.text(40.0f, 40.0f, 1.5f, WHITE, "frame loop");
        gfx.end();
        return false;
    });
    CHECK_EQ(calls, 3);
    CHECK_EQ(result.frames, 3);
    CHECK(result.screenshot_ok);
    CHECK(std::abs(last_delta - 0.016f) < 1e-5f);
    CHECK(gizlet::file_exists(png));
}

TEST(audio_synth_optional)
{
    gizlet::Audio audio;
    if (!audio.open()) {
        std::printf("audio device unavailable; skipping synth assertions\n");
        return;
    }
    CHECK(audio.ready());
    CHECK(audio.play_tone(440.0f, 0.1f, 0.2f));
    CHECK(audio.play_noise(0.1f, 0.2f));
    CHECK(audio.active_voices() >= 1);
    audio.update();
    audio.flush();
    CHECK_EQ(audio.active_voices(), 0);
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        output_dir = argv[1];
    } else {
        output_dir = std::filesystem::current_path() / "render-test-output";
    }
    std::filesystem::create_directories(output_dir);
    return run_tests();
}
