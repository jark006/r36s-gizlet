#include "game.hpp"
#include "scene.hpp"

#include "gizlet/gizlet.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

#ifndef SDK_DEMO_VERSION
#define SDK_DEMO_VERSION "dev"
#endif

namespace {

constexpr gizlet::ScoreSignature kScoreSignature{'S', 'D', 'K', 'D'};

void usage(const char *program)
{
    std::printf(
        "usage: %s [--self-test] [--version] [--help]\n"
        "  env GIZLET_SDK_FRAMES          在 N 帧后退出\n"
        "  env GIZLET_SDK_SCREENSHOT      保存最后一帧截图（建议绝对路径）\n"
        "  env GIZLET_SDK_AUTOPLAY=1      自动演示\n"
        "  env GIZLET_SDK_AUDIO=0         关闭音频\n"
        "  env GIZLET_SDK_DEBUG_STATE     title|help|play|pause|over\n"
        "  env GIZLET_SDK_WINDOW=WxH      桌面窗口尺寸\n"
        "  env GIZLET_SDK_FPS=1           显示 FPS\n"
        "  env GIZLET_SDK_DEMO_MUSIC      自定义音乐路径\n",
        program);
}

} // namespace

int main(int argc, char **argv)
{
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument{argv[index]};
        if (argument == "--self-test") {
            return sdk_demo::game_self_test() ? 0 : 1;
        }
        if (argument == "--version") {
            std::printf("sdk-demo %s\n", SDK_DEMO_VERSION);
            return 0;
        }
        if (argument == "--help" || argument == "-h") {
            usage(argv[0]);
            return 0;
        }
        std::fprintf(stderr, "unknown argument: %s\n", argv[index]);
        usage(argv[0]);
        return 2;
    }

    const gizlet::RunOptions options = gizlet::run_options();
    const bool chinese = gizlet::prefer_chinese();
    const auto &text = sdk_demo::strings(chinese);
    const auto score_path = gizlet::save_path("sdk-demo-score.bin");
    const int saved_best = gizlet::load_high_score(score_path, kScoreSignature).value_or(0);
    sdk_demo::Game game{saved_best};
    gizlet::GameMenu menu;

    if (const char *debug = options.debug_state) {
        const std::string_view state{debug};
        if (state == "help") {
            menu.show_help();
        } else if (state == "play") {
            game.start_round();
        } else if (state == "pause") {
            game.start_round();
            game.screen = gizlet::GameScreen::Pause;
        } else if (state == "over") {
            game.start_round();
            game.score = 3;
            game.victory = true;
            game.screen = gizlet::GameScreen::Over;
        }
    }

    if (options.autoplay && game.screen == gizlet::GameScreen::Title &&
        menu.dialog() == gizlet::MenuDialog::None) {
        game.start_round();
    }

    gizlet::DisplayConfig display_config{};
    display_config.title = chinese ? "Gizlet SDK 示例" : "Gizlet SDK Demo";
    display_config.width = options.window_width;
    display_config.height = options.window_height;
    gizlet::Display display;
    if (!display.open(display_config)) {
        std::fprintf(stderr, "sdk-demo: cannot open display\n");
        return 1;
    }

    gizlet::Gfx gfx;
    if (!gfx.init()) {
        std::fprintf(stderr, "sdk-demo: cannot initialize fonts\n");
        return 1;
    }
    for (const auto &line : text.help) {
        gfx.preload_text(line, 1.0f);
    }
    gfx.preload_text(text.title, 2.2f, gizlet::FontWeight::Bold);
    gfx.preload_text(text.subtitle, 0.9f);
    gfx.preload_text(text.goal, 1.0f);
    gfx.preload_text(text.hud_hint, 0.85f);
    gfx.preload_text(chinese ? "开始游戏 操作说明 退出游戏 继续游戏 重新开始 返回主菜单 取消"
                             : "Start Game How to Play Quit Game Resume Restart Main Menu Cancel",
                     1.0f);

    sdk_demo::Scene scene;
    if (!scene.init()) {
        std::fprintf(stderr, "sdk-demo: cannot initialize 3D renderer\n");
        return 1;
    }

    gizlet::Audio audio;
    gizlet::Music music;
    const bool audio_ok = options.audio && audio.open();
    if (audio_ok) {
        gizlet::run_music(audio, "GIZLET_SDK_DEMO_MUSIC", 0.22f, music);
    }

    int saved_score = saved_best;
    const auto save_best = [&] {
        if (options.persist_saves && game.best > saved_score &&
            gizlet::save_high_score(score_path, kScoreSignature, game.best)) {
            saved_score = game.best;
        }
    };

    const bool show_fps = gizlet::env_flag("GIZLET_SDK_FPS") || options.autoplay;
    gizlet::GameLoop loop(options, display);
    const auto result = loop.run(
        [&](const gizlet::Input &input, const gizlet::Clock &clock, float delta) {
            if (game.screen != gizlet::GameScreen::Play) {
                const auto command = menu.update(game.screen, input, delta);
                switch (command) {
                case gizlet::MenuCommand::None:
                    break;
                case gizlet::MenuCommand::Start:
                    game.start_round();
                    if (audio_ok) {
                        audio.play_tone(660.0f, 0.09f, 0.22f);
                    }
                    break;
                case gizlet::MenuCommand::Resume:
                    game.screen = gizlet::GameScreen::Play;
                    break;
                case gizlet::MenuCommand::Title:
                    game.screen = gizlet::GameScreen::Title;
                    game.score = 0;
                    game.victory = false;
                    break;
                case gizlet::MenuCommand::Exit:
                    return true;
                case gizlet::MenuCommand::Settings:
                case gizlet::MenuCommand::About:
                    break;
                }
            }

            if (game.screen == gizlet::GameScreen::Play &&
                menu.dialog() == gizlet::MenuDialog::None &&
                gizlet::action_pressed(input, gizlet::Action::Pause)) {
                game.screen = gizlet::GameScreen::Pause;
                if (audio_ok) {
                    audio.play_tone(440.0f, 0.08f, 0.18f);
                }
            }

            sdk_demo::GameEvents events{};
            if (game.screen == gizlet::GameScreen::Play) {
                events = game.update(input, delta, options.autoplay);
            } else {
                game.update_ambient(delta);
            }
            if (audio_ok) {
                if (events.collected) {
                    audio.play_tone(760.0f + static_cast<float>(game.score) * 60.0f, 0.09f, 0.24f);
                }
                if (events.finished) {
                    if (events.victory) {
                        for (const float pitch : {523.25f, 659.25f, 783.99f}) {
                            audio.play_tone(pitch, 0.22f, 0.22f);
                        }
                    } else {
                        audio.play_tone(220.0f, 0.35f, 0.25f);
                    }
                }
            }
            if (events.finished) {
                save_best();
            }

            scene.draw(game, gfx, menu, clock, show_fps);
            if (audio_ok) {
                music.update();
                audio.update();
            }
            return false;
        });

    save_best();
    return result.screenshot_ok ? 0 : 1;
}
