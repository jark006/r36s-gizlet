// 用实际Scene与字体检查P08任务、记录和模型；合成状态不代表玩家试玩。
#include "game.hpp"
#include "scene.hpp"
#include "gizlet/gizlet.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

int main(int argc, char **argv)
{
    if (argc != 4)
    {
        return 2;
    }
    using namespace energy_island;
    const auto output = std::filesystem::absolute(argv[1]);
    std::filesystem::create_directories(output);
    gizlet::Display display;
    if (!display.open({.title = "Energy Island production review",
                       .width = std::atoi(argv[2]),
                       .height = std::atoi(argv[3]),
                       .target_fps = 30}))
    {
        return 1;
    }
    gizlet::Gfx gfx;
    const std::string font = gizlet::asset_path("assets/fonts/fallback.otf");
    gizlet::GfxConfig config;
    config.base_font_size = 24;
    config.font_regular = font.c_str();
    config.font_bold = font.c_str();
    Scene scene;
    gizlet::InputDevice input;
    if (!gfx.init(config) || !scene.init())
    {
        return 1;
    }
    const std::array names{"journey", "task-materials", "task-scroll", "core-blocked",
                           "reply-ready", "reply-complete", "seed-before", "seed-after",
                           "chime-before", "chime-after", "tide-before", "tide-after",
                           "home-before", "home-after", "model-seed", "model-chime",
                           "model-tide", "model-home"};
    for (bool chinese : {true, false})
    {
        for (std::size_t index = 0; index < names.size(); ++index)
        {
            Game game;
            game.new_game();
            game.chinese = chinese;
            game.state.game_seconds = 5.8f;
            if (index == 0)
            {
                game.panel = Panel::Journal;
                game.tab = 4;
                game.selection = 5;
            }
            else if (index <= 5)
            {
                game.panel = Panel::Task;
                game.page = index <= 2 ? 1 : index == 3 ? 5 : 6;
                game.state.places[2].discovered = true;
                game.text_scroll = index == 2 ? 7 : 0;
                if (index >= 4)
                {
                    for (int place = 2; place <= 5; ++place)
                    {
                        game.state.places[place] = {true, true, false};
                    }
                    game.state.ending_seen = index == 5;
                }
            }
            else if (index <= 13)
            {
                const int record = static_cast<int>((index - 6) / 2);
                const bool repaired = index % 2 == 1;
                game.panel = Panel::Record;
                game.target = {TargetKind::Record, record};
                game.page = 100;
                game.state.read_records = 1u << record;
                game.state.places[static_cast<int>(records()[record].region)].discovered = true;
                if (repaired)
                {
                    for (int place = 2; place <= 5; ++place)
                    {
                        game.state.places[place] = {true, true, false};
                    }
                    game.state.shelter = true;
                    game.state.ending_seen = true;
                }
            }
            else
            {
                const int record = static_cast<int>(index - 14);
                game.panel = Panel::None;
                game.state.player = records()[record].position + gizlet::Vec3{2, 0, -1.2f};
                game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
                game.state.camera_yaw = 3.1415927f;
                game.state.camera_distance = 6;
                game.state.camera_pitch = 0.55f;
                const int region = static_cast<int>(records()[record].region);
                game.state.places[region] = {true, region >= 2, false};
                game.state.last_safe = region;
                game.state.hints = false;
            }
            scene.prepare(game, display.width());
            scene.sync_geometry(game);
            if (index >= 14)
            {
                game.target = {TargetKind::Record, static_cast<int>(index - 14)};
                gizlet::Vec3 position;
                if (!game.find_interaction_position(game.target, position))
                {
                    return 1;
                }
                game.state.player = position;
                game.notice.clear();
                game.notice_time = 0;
            }
            if (!scene.ready() || !game.valid_state(game.state))
            {
                std::fprintf(stderr, "P08捕获输入或场景未就绪：%s\n", names[index]);
                return 1;
            }
            const auto snapshot = game.encode_snapshot();
            const auto path = output / (std::string(chinese ? "zh-" : "en-") + names[index] + ".png");
            for (int frame = 0; frame < 3; ++frame)
            {
                display.begin_frame();
                scene.draw(game, gfx, input, display.width(), display.height(), 30, false);
                if (frame == 2 && !display.screenshot(path.c_str()))
                {
                    return 1;
                }
                display.end_frame();
            }
            if (game.encode_snapshot() != snapshot)
            {
                std::fprintf(stderr, "P08捕获改变了世界状态\n");
                return 1;
            }
            std::printf("%s\n", path.c_str());
        }
    }
    return 0;
}
