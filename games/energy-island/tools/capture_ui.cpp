// 使用实际规则文案与Scene捕获诊断界面；合成状态不作为商店截图或试玩证据。
#include "game.hpp"
#include "scene.hpp"
#include "gizlet/gizlet.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <string>

int main(int argc, char **argv)
{
    if (argc != 4)
    {
        return 2;
    }
    const std::filesystem::path output = std::filesystem::absolute(argv[1]);
    std::filesystem::create_directories(output);
    gizlet::Display display;
    if (!display.open({.title = "Energy Island UI Probe",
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
    const char *regular = gizlet::env_string("ENERGY_ISLAND_CAPTURE_FONT");
    const char *bold = gizlet::env_string("ENERGY_ISLAND_CAPTURE_BOLD_FONT");
    config.font_regular = regular ? regular : font.c_str();
    config.font_bold = bold ? bold : config.font_regular;
    energy_island::Scene scene;
    gizlet::InputDevice input;
    if (!gfx.init(config) || !scene.init())
    {
        return 1;
    }
    const char *cases[] = {"intro",          "help",          "brace",        "wire",
                           "shelter",        "press",         "garden",       "wind",
                           "tide",           "core",          "energy-empty", "energy-full",
                           "record",         "ending-0",      "ending-1",     "save-failed",
                           "map-discovered", "energy-garden", "energy-wind",  "energy-tide",
                           "face-north",     "face-east",     "face-south",   "face-west",
                           "scene-garden-raw", "scene-garden-restored", "scene-wind-raw",
                           "scene-wind-restored", "scene-tide-raw", "scene-tide-restored",
                           "scene-core-raw", "scene-core-restored"};
    const int first_case = gizlet::env_flag("ENERGY_ISLAND_CAPTURE_SCENE_ONLY") ? 24 : 0;
    for (const bool chinese : {true, false})
    {
        for (int index = first_case; index < static_cast<int>(std::size(cases)); ++index)
        {
            using namespace energy_island;
            Game game;
            game.new_game();
            game.chinese = chinese;
            if (index == 0 || index == 1)
            {
                game.panel = index == 0 ? Panel::Intro : Panel::Help;
            }
            else if (index == 2 || index == 3)
            {
                game.panel = Panel::Craft;
                game.selection = index - 2;
            }
            else if (index >= 4 && index <= 9)
            {
                const int place = index < 6 ? 0 : index - 4;
                game.panel = Panel::Facility;
                game.target = {TargetKind::Place, place};
                game.selection = index < 6 ? index - 3 : 0;
            }
            else
            {
                game.panel = Panel::Journal;
                game.tab = 3;
                if (index == 11 || index == 13 || index == 14 || index == 16 || index >= 17)
                {
                    game.state.inventory.fill(100);
                    for (int place = 2; place <= 5; ++place)
                    {
                        game.state.player = places()[place].position;
                        if (!game.perform({CommandType::Repair, place}))
                        {
                            return 1;
                        }
                    }
                    for (auto &place : game.state.places)
                    {
                        place.discovered = true;
                    }
                    for (int boost = 0; boost < kBoostCount; ++boost)
                    {
                        if (!game.perform({CommandType::BoostToggle, boost}))
                        {
                            return 1;
                        }
                    }
                }
                if (index == 12)
                {
                    game.panel = Panel::Record;
                    game.target = {TargetKind::Record, 2};
                }
                else if (index == 13 || index == 14)
                {
                    game.panel = Panel::Ending;
                    game.page = index - 13;
                }
                else if (index == 15)
                {
                    game.panel = Panel::Pause;
                }
                else if (index == 16)
                {
                    game.tab = 0;
                }
                else if (index >= 17)
                {
                    game.selection = index - 16;
                }
                if (index >= 20 && index < 24)
                {
                    game.panel = Panel::None;
                    game.state.player = game.safe_position(1);
                    game.state.camera_yaw = 0;
                    game.state.camera_distance = 4;
                    const float headings[] = {0, 1.5707963f, 3.1415927f, -1.5707963f};
                    game.state.facing = headings[index - 20];
                    game.state.hints = false;
                }
                else if (index >= 24)
                {
                    game.new_game();
                    const int place = 2 + (index - 24) / 2;
                    if (index % 2 == 1)
                    {
                        game.state.inventory.fill(100);
                        for (int repaired = 2; repaired <= place; ++repaired)
                        {
                            game.state.player = places()[repaired].position;
                            if (!game.perform({CommandType::Repair, repaired}))
                            {
                                return 1;
                            }
                        }
                    }
                    game.state.places[place].discovered = true;
                    game.state.player = places()[place].position + gizlet::Vec3{0, 0, -8};
                    game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
                    game.state.camera_yaw = game.state.facing = 3.1415927f;
                    game.state.camera_pitch = 0.38f;
                    game.state.camera_distance = 10;
                    game.state.hints = false;
                }
            }
            game.notice.clear();
            game.repair_flash = game.collect_progress = 0;
            if (index == 15)
            {
                game.notice =
                    chinese
                        ? "原存档无法读取，已保留；确认新游戏后才能写入"
                        : "Original save unreadable and kept. Confirm a new game before writing.";
                game.notice_time = 12;
            }
            scene.prepare(game, display.width());
            if (!scene.ready())
            {
                return 1;
            }
            const auto name = std::string(chinese ? "zh-" : "en-") + cases[index];
            const auto path = output / (name + ".png");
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
            std::printf("UI %s %dx%d captured\n", name.c_str(), display.width(), display.height());
        }
    }
    return 0;
}
