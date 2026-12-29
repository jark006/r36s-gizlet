// 使用实际规则文案与Scene捕获诊断界面；合成状态不作为商店截图或试玩证据。
#include "game.hpp"
#include "scene.hpp"
#include "scene_pose.hpp"
#include "gizlet/gizlet.hpp"

#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <string>
#include <utility>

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
    const char *cases[] = {"intro",
                           "help",
                           "brace",
                           "wire",
                           "shelter",
                           "press",
                           "garden",
                           "wind",
                           "tide",
                           "core",
                           "energy-empty",
                           "energy-full",
                           "record",
                           "ending-0",
                           "ending-1",
                           "save-failed",
                           "map-discovered",
                           "energy-garden",
                           "energy-wind",
                           "energy-tide",
                           "face-north",
                           "face-east",
                           "face-south",
                           "face-west",
                           "scene-garden-raw",
                           "scene-garden-restored",
                           "scene-wind-raw",
                           "scene-wind-restored",
                           "scene-tide-raw",
                           "scene-tide-restored",
                           "scene-core-raw",
                           "scene-core-restored",
                           "interaction-new",
                           "interaction-collect",
                           "interaction-notice",
                           "companion-new",
                           "companion-restored",
                           "companion-priority",
                           "companion-page-new",
                           "companion-page-restored",
                           "companion-page-scroll",
                           "repair-pending",
                           "repair-world",
                           "repair-paused",
                           "repair-camp",
                           "interaction-facility",
                           "companion-hints-off",
                           "interaction-record",
                           "repair-view-0",
                           "repair-view-90",
                           "repair-view-180",
                           "repair-view-270",
                           "repair-view-late-0",
                           "repair-view-late-90",
                           "repair-view-late-180",
                           "repair-view-late-270",
                           "route-home-front",
                           "route-home-back",
                           "route-home-read",
                           "landing-blue-rope",
                           "chime-still",
                           "chime-restored",
                           "chime-export-off",
                           "channel-dry",
                           "channel-restored",
                           "channel-flow",
                           "channel-export-off",
                           "channel-revisit",
                           "core-dim",
                           "core-pulse",
                           "core-steady",
                           "core-sequence",
                           "core-export-off",
                           "core-ending",
                           "core-beacon-dim",
                           "core-beacon-steady",
                           "motion-idle",
                           "motion-walk",
                           "motion-sprint",
                           "motion-stop",
                           "motion-collect",
                           "motion-jump",
                           "motion-landing",
                           "motion-garden-pending",
                           "motion-garden-early",
                           "motion-garden-late",
                           "motion-wind-early",
                           "motion-wind-late",
                           "motion-tide-early",
                           "motion-tide-late",
                           "motion-core-early",
                           "motion-core-late",
                           "hud-core-front",
                           "hud-core-side",
                           "hud-core-companion",
                           "hud-core-notice",
                           "hud-core-default",
                           "hud-core-default-notice",
                           "camera-core-default",
                           "camera-core-interaction",
                           "camera-core-side",
                           "camera-core-continue",
                           "camera-core-notice",
                           "camera-core-companion",
                           "camera-workshop-crossing",
                           "camera-workshop-near",
                           "camera-shelter-0",
                           "camera-shelter-90",
                           "camera-shelter-180",
                           "camera-shelter-270",
                           "camera-core-back",
                           "camera-shelter-high",
                           "camera-core-raw",
                           "camera-workshop-open"};
    const bool camera_only = gizlet::env_flag("ENERGY_ISLAND_CAPTURE_CAMERA_ONLY");
    const bool motion_only = gizlet::env_flag("ENERGY_ISLAND_CAPTURE_MOTION_ONLY");
    const bool environment_only = gizlet::env_flag("ENERGY_ISLAND_CAPTURE_ENVIRONMENT_ONLY");
    const bool p07_only = gizlet::env_flag("ENERGY_ISLAND_CAPTURE_P07_ONLY");
    const bool scene_only = gizlet::env_flag("ENERGY_ISLAND_CAPTURE_SCENE_ONLY");
    const int first_case = camera_only        ? 98
                           : motion_only      ? 76
                           : environment_only ? 56
                           : p07_only         ? 32
                           : scene_only       ? 24
                                              : 0;
    const int last_case = camera_only        ? static_cast<int>(std::size(cases))
                          : motion_only      ? 98
                          : environment_only ? 76
                          : p07_only         ? 56
                          : scene_only       ? 32
                                             : static_cast<int>(std::size(cases));
    for (const bool chinese : {true, false})
    {
        for (int index = first_case; index < last_case; ++index)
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
            else if (index < 32)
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
                    game.motion.gait = 1;
                    game.state.hints = false;
                }
                else if (index >= 24 && index < 32)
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
                    game.state.player.y =
                        game.ground_height(game.state.player.x, game.state.player.z);
                    game.state.camera_yaw = game.state.facing = 3.1415927f;
                    game.state.camera_pitch = 0.38f;
                    game.state.camera_distance = 10;
                    game.state.hints = false;
                }
            }
            game.notice.clear();
            game.repair_flash = game.collect_progress = 0;
            if (index >= 32)
            {
                game.panel = Panel::None;
                game.state.hints = true;
                const auto view_place = [&](int place)
                {
                    game.state.player = places()[place].position + gizlet::Vec3{0, 0, -8};
                    game.state.player.y =
                        game.ground_height(game.state.player.x, game.state.player.z);
                    game.state.camera_yaw = game.state.facing = 3.1415927f;
                    game.state.camera_pitch = 0.38f;
                    game.state.camera_distance = 10;
                };
                const auto repair_through = [&](int last)
                {
                    game.state.inventory.fill(100);
                    for (int place = 2; place <= last; ++place)
                    {
                        game.state.player = places()[place].position;
                        if (!game.perform({CommandType::Repair, place}))
                        {
                            return false;
                        }
                    }
                    return true;
                };
                const auto companion = [&]
                {
                    const auto lines = game.companion_lines();
                    game.companion_notice = lines.size() > 1 ? lines.back() : "";
                    game.companion_notice_time = 6;
                };
                if (index == 33 || index == 34)
                {
                    game.state.player = nodes()[0].position;
                    game.state.player.y =
                        game.ground_height(game.state.player.x, game.state.player.z);
                    game.target = {TargetKind::Node, 0};
                    game.collect_progress = 1.2f;
                }
                else if (index == 35 || index == 37 || index == 46)
                {
                    companion();
                    game.state.hints = index != 46;
                }
                else if (index == 36)
                {
                    if (!repair_through(2))
                    {
                        return 1;
                    }
                    view_place(2);
                    game.notice.clear();
                    companion();
                    game.repair_flash = 0;
                }
                else if (index >= 38 && index <= 40)
                {
                    if (index >= 39 && !repair_through(index == 40 ? 5 : 2))
                    {
                        return 1;
                    }
                    if (index == 40)
                    {
                        game.state.read_records = (1u << records().size()) - 1;
                        game.text_scroll = 100;
                    }
                    game.notice.clear();
                    game.repair_flash = 0;
                    game.panel = Panel::Companion;
                }
                else if (index >= 41 && index <= 43)
                {
                    if (!repair_through(2))
                    {
                        return 1;
                    }
                    view_place(2);
                    game.target = {TargetKind::Place, 2};
                    game.repair_place = 2;
                    game.panel = index == 41   ? Panel::Facility
                                 : index == 43 ? Panel::Pause
                                               : Panel::None;
                    game.repair_flash = index == 41 ? 0 : 0.9f;
                }
                else if (index == 44)
                {
                    game.state.inventory.fill(100);
                    if (!game.perform({CommandType::Shelter, 0}))
                    {
                        return 1;
                    }
                    view_place(0);
                    game.target = {TargetKind::Place, 0};
                    game.repair_place = 0;
                    game.repair_flash = 0.9f;
                }
                else if (index == 45)
                {
                    view_place(0);
                    game.target = {TargetKind::Place, 0};
                }
                else if (index == 47)
                {
                    game.state.player = records()[0].position;
                    game.state.player.y =
                        game.ground_height(game.state.player.x, game.state.player.z);
                    game.target = {TargetKind::Record, 0};
                }
                else if (index >= 48 && index < 56)
                {
                    if (!repair_through(2))
                    {
                        return 1;
                    }
                    game.state.player = game.safe_position(2);
                    game.state.camera_yaw = static_cast<float>((index - 48) % 4) * 1.57079632679f;
                    game.state.camera_pitch = 0.38f;
                    game.state.camera_distance = 7;
                    game.state.hints = false;
                    game.repair_place = 2;
                    game.repair_flash = index < 52 ? 0.9f : 0.5f;
                    game.motion.tool = 1;
                    game.notice.clear();
                    game.notice_time = 0;
                    game.companion_notice.clear();
                    game.companion_notice_time = 0;
                    game.panel = Panel::None;
                }
                if (index == 34 || index == 37)
                {
                    game.notice =
                        chinese
                            ? "原存档无法读取，已保留；确认新游戏后才能写入"
                            : "Original save unreadable and kept. Confirm a new game before writing.";
                    game.notice_time = 12;
                }
            }
            if (index == 15)
            {
                game.notice =
                    chinese
                        ? "原存档无法读取，已保留；确认新游戏后才能写入"
                        : "Original save unreadable and kept. Confirm a new game before writing.";
                game.notice_time = 12;
            }
            if (index >= 56 && index < 76)
            {
                game.new_game();
                game.chinese = chinese;
                game.panel = Panel::None;
                game.state.hints = false;
                game.state.game_seconds = 0;
                game.notice.clear();
                const auto repair = [&](int place)
                {
                    game.state.inventory.fill(100);
                    game.state.player = places()[place].position;
                    if (!game.perform({CommandType::Repair, place}))
                    {
                        return false;
                    }
                    game.repair_flash = 0;
                    game.repair_place = -1;
                    game.notice.clear();
                    return true;
                };
                const auto view = [&](gizlet::Vec3 p, float yaw, float distance = 7)
                {
                    game.state.player = p;
                    game.state.player.y = game.ground_height(p.x, p.z);
                    game.state.camera_yaw = game.state.facing = yaw;
                    game.state.camera_pitch = 0.48f;
                    game.state.camera_distance = distance;
                };
                if (index <= 58)
                {
                    const auto direction =
                        gizlet::normalized(places()[0].position - records()[3].position);
                    const gizlet::Vec3 side{direction.z, 0, -direction.x};
                    const float sign = index == 57 ? -1.0f : 1.0f;
                    view(records()[3].position + side * (3 * sign),
                         std::atan2(side.x * sign, side.z * sign), 4);
                    if (index == 58)
                    {
                        game.state.read_records = 1u << 3;
                    }
                }
                else if (index == 59)
                {
                    view(places()[0].position + gizlet::Vec3{-4, 0, -4}, 0.8f, 9);
                }
                else if (index <= 62)
                {
                    if (index != 60 && !repair(3))
                    {
                        return 1;
                    }
                    game.state.places[3].export_enabled = index == 61;
                    game.state.game_seconds = 1.0f;
                    view(records()[1].position + gizlet::Vec3{0, 0, -3}, 3.1415927f, 4);
                }
                else if (index <= 67)
                {
                    if (index != 63 && !repair(2))
                    {
                        return 1;
                    }
                    game.state.places[2].export_enabled = index != 63 && index != 66;
                    game.state.game_seconds = index == 65 ? 1.2f : 0;
                    if (index == 67)
                    {
                        Game loaded;
                        if (loaded.restore_snapshot(game.encode_snapshot()) != LoadStatus::Ok)
                        {
                            return 1;
                        }
                        game = std::move(loaded);
                        game.chinese = chinese;
                        game.panel = Panel::None;
                    }
                    view(places()[2].position + gizlet::Vec3{-3, 0, 9.5f}, 0, 4);
                }
                else
                {
                    if (index >= 70 && index != 74)
                    {
                        for (int place = 2; place <= 5; ++place)
                        {
                            if (!repair(place))
                            {
                                return 1;
                            }
                            if (index == 72)
                            {
                                game.state.places[place].export_enabled = false;
                            }
                        }
                    }
                    game.state.game_seconds = index == 69 || index == 74 ? 0.6f
                                              : index == 71              ? 2.0f
                                                                         : 0;
                    game.state.ending_seen = index == 73;
                    view(places()[5].position + gizlet::Vec3{0, 0, 5.5f}, index >= 74 ? 0.35f : 0,
                         10);
                    game.state.camera_pitch = 0.22f;
                }
            }
            if (index >= 76 && index < 98)
            {
                game.new_game();
                game.chinese = chinese;
                game.panel = Panel::None;
                game.notice.clear();
                game.notice_time = 0;
                game.state.player = game.safe_position(1);
                game.state.camera_yaw = 0.35f;
                game.state.camera_distance = 4;
                game.walk_phase = 0.9f;
                if (index <= 82)
                {
                    game.motion.gait = index == 77 || index == 78 ? 1 : index == 79 ? 0.12f : 0;
                    game.motion.sprint = index == 78 ? 1 : 0;
                    game.motion.tool = index == 80 ? 1 : 0;
                    game.motion.tool_phase = 0.8f;
                    game.motion.jump = index == 81 ? 1 : 0;
                    game.motion.landing = index == 82 ? 1 : 0;
                    if (index == 81)
                    {
                        game.state.player.y += 0.65f;
                    }
                }
                else
                {
                    const int place = index < 86 ? 2 : index < 88 ? 3 : index < 90 ? 4 : 5;
                    game.state.inventory.fill(100);
                    for (int restored = 2; restored <= place; ++restored)
                    {
                        game.state.player = places()[restored].position;
                        if (!game.perform({CommandType::Repair, restored}))
                        {
                            return 1;
                        }
                    }
                    if (index == 83)
                    {
                        game.panel = Panel::Facility;
                        game.target = {TargetKind::Place, 2};
                    }
                    else
                    {
                        // 实际B路径开始一次反馈；其后仅合成时间采样，不模拟玩家取得材料。
                        game.panel = Panel::Facility;
                        game.target = {TargetKind::Place, place};
                        gizlet::Input back;
                        back.held_mask = back.pressed_mask = gizlet::button_bit(gizlet::Button::B);
                        game.update(back, 0);
                        const float elapsed = index >= 92 ? 1.3f : index % 2 == 0 ? 0.18f : 1.02f;
                        for (int frame = 0; frame < static_cast<int>(elapsed / 0.03f); ++frame)
                        {
                            game.update({}, 0.03f);
                        }
                    }
                    game.state.player =
                        places()[place].position + gizlet::Vec3{0, 0, place == 5 ? 5.5f : -7};
                    game.state.player.y =
                        game.ground_height(game.state.player.x, game.state.player.z);
                    game.state.camera_yaw = place == 5 ? 0 : 3.1415927f;
                    game.state.camera_distance = 10;
                    game.state.camera_pitch = place == 5 ? 0.315f : 0.38f;
                    game.notice.clear();
                    game.notice_time = 0;
                    game.companion_notice.clear();
                    game.companion_notice_time = 0;
                    if (index == 93)
                    {
                        game.state.camera_yaw = 0.35f;
                    }
                    if (index >= 96)
                    {
                        game.state.camera_pitch = 0.38f;
                        game.state.camera_distance = 7;
                    }
                    if (index == 94)
                    {
                        game.companion_notice = game.companion_lines().back();
                        game.companion_notice_time = 10;
                    }
                    if (index == 95 || index == 97)
                    {
                        game.notice = chinese ? "中枢已恢复，去接听云岚的回答。"
                                              : "The core is restored. Receive Yun Lan's reply.";
                        game.notice_time = 10;
                    }
                }
            }
            if (index >= 98)
            {
                game.new_game();
                game.chinese = chinese;
                game.panel = Panel::None;
                game.state.inventory.fill(100);
                if (index <= 103 || index == 110 || index == 112)
                {
                    for (int place = 2; place <= 5; ++place)
                    {
                        game.state.player = places()[place].position;
                        if (index != 112 && !game.perform({CommandType::Repair, place}))
                        {
                            return 1;
                        }
                    }
                    game.state.places[5].discovered = true;
                    game.state.player = places()[5].position + gizlet::Vec3{0, 0,
                                                                            index == 110  ? -4.0f
                                                                            : index == 99 ? 2.39f
                                                                                          : 5.5f};
                    game.state.camera_yaw = index == 100 ? 0.35f : 0;
                    game.state.camera_distance = 7;
                    if (index == 101)
                    {
                        if (game.restore_snapshot(game.encode_snapshot()) != LoadStatus::Ok)
                        {
                            return 1;
                        }
                        game.panel = Panel::None;
                    }
                }
                else
                {
                    game.state.player = places()[0].position;
                    if (!game.perform({CommandType::Shelter, 0}))
                    {
                        return 1;
                    }
                    game.state.player =
                        places()[0].position + (index == 104   ? gizlet::Vec3{1, 0, 0}
                                                : index == 105 ? gizlet::Vec3{3.3f, 0, -5.6f}
                                                : index == 113 ? gizlet::Vec3{0, 0, 5}
                                                               : gizlet::Vec3{4.9f, 0, 3.5f});
                    game.state.camera_yaw = index == 104 ? 2.426f
                                            : index == 105 || index >= 111
                                                ? 0
                                                : static_cast<float>(index - 106) * 1.57079632679f;
                    game.state.camera_distance = index == 105 ? 4 : 7;
                    game.state.camera_pitch = index == 111                   ? 0.96f
                                              : index == 104 || index == 105 ? 0.315f
                                                                             : 0.38f;
                }
                game.state.player.y = game.ground_height(game.state.player.x, game.state.player.z);
                if (game.restore_snapshot(game.encode_snapshot()) != LoadStatus::Ok)
                {
                    return 1;
                }
                game.panel = Panel::None;
                game.update({}, 0);
                game.notice.clear();
                game.notice_time = 0;
                game.companion_notice.clear();
                game.companion_notice_time = 0;
                if (index == 102)
                {
                    game.notice = chinese ? "中枢已恢复，去接听云岚的回答。"
                                          : "The core is restored. Receive Yun Lan's reply.";
                    game.notice_time = 10;
                }
                if (index == 103)
                {
                    game.companion_notice = game.companion_lines().back();
                    game.companion_notice_time = 10;
                }
            }
            if (index >= 76 && !game.valid_state(game.state))
            {
                std::fprintf(stderr, "动作诊断输入不是合法世界状态：%s\n", cases[index]);
                return 1;
            }
            scene.prepare(game, display.width());
            if (!scene.ready())
            {
                return 1;
            }
            const auto name = std::string(chinese ? "zh-" : "en-") + cases[index];
            const auto path = output / (name + ".png");
            const auto before = game.encode_snapshot();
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
            if (game.encode_snapshot() != before)
            {
                std::fprintf(stderr, "诊断绘制改变了世界快照：%s\n", name.c_str());
                return 1;
            }
            if (index >= 98)
            {
                const auto view = scene.camera_view();
                const auto stats = scene.camera_stats();
                std::printf(
                    "{\"case\":\"%s\",\"eye\":[%.6f,%.6f,%.6f],\"target\":[%.6f,%.6f,%.6f],\"framed\":%s,\"blocked\":%s,\"queries\":%zu,\"nodes\":%zu,\"triangles\":%zu,\"query_us\":%.3f}\n",
                    name.c_str(), view.eye.x, view.eye.y, view.eye.z, view.target.x, view.target.y,
                    view.target.z, view.framed ? "true" : "false", view.blocked ? "true" : "false",
                    stats.queries, stats.nodes, stats.triangles, stats.query_us);
            }
            std::printf("UI %s %dx%d captured calls=%d submitted=%d static=%d\n", name.c_str(),
                        display.width(), display.height(), scene.draw_calls(),
                        scene.submitted_triangles(), scene.triangles());
        }
    }
    return 0;
}
