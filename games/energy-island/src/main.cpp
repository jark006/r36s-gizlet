#include "game.hpp"
#include "scene.hpp"
#include "gizlet/gizlet.hpp"

#if defined(__EMSCRIPTEN__)
#include "platform_web.hpp"
#include <emscripten.h>
#else
#include <fcntl.h>
#include <sys/resource.h>
#include <unistd.h>
#include <future>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#ifndef ENERGY_ISLAND_VERSION
#define ENERGY_ISLAND_VERSION "dev"
#endif

namespace energy_island
{
namespace
{
volatile std::sig_atomic_t stop_requested{};
void stop_signal(int)
{
    stop_requested = 1;
}
using Steady = std::chrono::steady_clock;

class Saves
{
  public:
    explicit Saves(bool enabled) : enabled_(enabled)
    {
    }

    void load(Game &game)
    {
        if (!enabled_)
        {
            return;
        }
        const auto current = read("island.save");
        if (read_failed_)
        {
            protected_ = true;
            game.has_save = false;
            game.save_requested = false;
            game.notice =
                game.chinese
                    ? "原存档无法读取，已保留；确认新游戏后才能写入"
                    : "Original save unreadable and kept. Confirm a new game before writing.";
            game.notice_time = 12;
            return;
        }
        if (!current)
        {
#if !defined(__EMSCRIPTEN__)
            std::error_code current_error;
            if (std::filesystem::exists(gizlet::save_path("island.save"), current_error) ||
                current_error)
            {
                protected_ = true;
                game.has_save = false;
                game.save_requested = false;
                game.notice =
                    game.chinese
                        ? "原存档无法读取，已保留；确认新游戏后才能写入"
                        : "Original save unreadable and kept. Confirm a new game before writing.";
                game.notice_time = 12;
                return;
            }
#endif
            if (const auto backup = read("island.previous"))
            {
                const auto status = game.restore_snapshot(*backup);
                if (status == LoadStatus::Ok || status == LoadStatus::Migrated)
                {
                    last_ = *backup;
                    game.notice = game.chinese ? "已从上一完整存档恢复"
                                               : "Restored the previous complete save.";
                    game.notice_time = 8;
                    return;
                }
                protected_ = true;
            }
            protected_ |= read_failed_;
#if !defined(__EMSCRIPTEN__)
            std::error_code error;
            protected_ |= std::filesystem::exists(gizlet::save_path("island.save"), error);
            error.clear();
            protected_ |= std::filesystem::exists(gizlet::save_path("island.previous"), error) &&
                          last_.empty();
#endif
            if (protected_)
            {
                game.has_save = false;
                game.save_requested = false;
                game.notice = game.chinese
                                  ? "原存档已保留；确认新游戏后才会写入"
                                  : "Original save kept. Confirm a new game before saving.";
                game.notice_time = 12;
            }
            return;
        }
        const auto status = game.restore_snapshot(*current);
        if (status == LoadStatus::Ok || status == LoadStatus::Migrated)
        {
            last_ = *current;
            game.save_requested = status == LoadStatus::Migrated;
            return;
        }
        if (status != LoadStatus::Future)
        {
            if (const auto backup = read("island.previous"))
            {
                const auto backup_status = game.restore_snapshot(*backup);
                if (backup_status == LoadStatus::Ok || backup_status == LoadStatus::Migrated)
                {
                    last_ = *backup;
                    game.notice =
                        game.chinese
                            ? "当前存档损坏，已恢复上一完整状态"
                            : "Current save damaged. Restored the previous complete state.";
                    game.notice_time = 8;
                    return;
                }
            }
        }
        protected_ = true;
        game.has_save = false;
        game.save_requested = false;
        game.notice = game.chinese ? "原存档已保留；确认新游戏后才会写入"
                                   : "Original save kept. Confirm a new game before saving.";
        game.notice_time = 12;
    }

    bool save(Game &game, bool notify = false)
    {
        try
        {
            return save_impl(game, notify);
        }
        catch (...)
        {
            game.notice = game.chinese ? "保存失败，成果仍在内存；可重试"
                                       : "Save failed. Progress kept in memory; retry saving.";
            game.notice_time = 6;
            return false;
        }
    }

    bool save_impl(Game &game, bool notify)
    {
        if (game.placement_blocked() || game.placement_pending())
        {
            game.save_requested = false;
            // 允许退出，但不把无法放置的内存状态覆盖到current或previous。
            return true;
        }
        if (!enabled_)
        {
            game.save_requested = false;
            return true;
        }
        if (protected_)
        {
            game.notice =
                game.chinese ? "存档受保护；原文件未覆盖" : "Save protected. Original file kept.";
            game.notice_time = 5;
            game.save_requested = false;
            return false;
        }
        const auto next = game.encode_snapshot();
        if (next.empty() || (!last_.empty() && !write("island.previous", last_)) ||
            !write("island.save", next))
        {
            game.notice = game.chinese ? "保存失败，成果仍在内存；可重试"
                                       : "Save failed. Progress kept in memory; retry saving.";
            game.notice_time = 6;
            return false;
        }
        last_ = next;
        game.has_save = true;
        game.save_requested = false;
        if (notify)
        {
#if defined(__EMSCRIPTEN__)
            game.notice = game.chinese ? "已提交保存" : "Save submitted";
#else
            game.notice = game.chinese ? "已保存" : "Saved";
#endif
            game.notice_time = 2;
        }
        return true;
    }

    bool protected_save() const
    {
        return protected_;
    }
    void confirm_new_game()
    {
        protected_ = false;
        last_.clear();
    }

  private:
    std::optional<std::string> read(std::string_view key)
    {
        read_failed_ = false;
#if defined(__EMSCRIPTEN__)
        auto result = platform_web_load(key);
        read_failed_ = platform_web_load_failed();
        return result;
#else
        const auto path = gizlet::save_path(std::string{key});
        std::error_code error;
        const auto size = std::filesystem::file_size(path, error);
        if (error || size > 256 * 1024)
        {
            return std::nullopt;
        }
        return gizlet::save_read_text(path);
#endif
    }

    bool write(std::string_view key, std::string_view text)
    {
#if defined(__EMSCRIPTEN__)
        return platform_web_save(key, text);
#else
        const auto path = gizlet::save_path(std::string{key});
        if (!gizlet::save_write_text(path, text))
        {
            return false;
        }
        const int fd = ::open(path.parent_path().c_str(), O_RDONLY | O_DIRECTORY);
        if (fd < 0)
        {
            return false;
        }
        const bool ok = ::fsync(fd) == 0;
        ::close(fd);
        return ok;
#endif
    }
    bool enabled_{}, protected_{}, read_failed_{};
    std::string last_;
};

class Replay
{
  public:
    gizlet::Input next(Game &game)
    {
        gizlet::Input input;
        game.panel = Panel::None;
        if (stage_ < 6)
        {
            const int place = stage_ < 2 ? 0 : stage_;
            const bool finished = stage_ == 0   ? game.state.shelter
                                  : stage_ == 1 ? game.state.press
                                                : game.state.places[place].repaired;
            if (finished)
            {
                ++stage_;
                waypoint_key_ = -999;
                return input;
            }
            Inventory cost = stage_ == 0   ? Inventory{6, 4, 0, 0, 0}
                             : stage_ == 1 ? Inventory{0, 4, 0, 2, 2}
                                           : places()[place].cost;
            const int braces = std::max(0, cost[3] - game.state.inventory[3]);
            const int wires = std::max(0, cost[4] - game.state.inventory[4]);
            const int batch = game.crafted_quantity();
            cost[0] += ((braces + batch - 1) / batch) * 2;
            cost[1] += (braces + batch - 1) / batch;
            cost[2] += ((wires + batch - 1) / batch) * 2;
            for (int item = 0; item < 3; ++item)
            {
                if (game.state.inventory[item] >= cost[item])
                {
                    continue;
                }
                int best = -1;
                float distance = 10000;
                for (std::size_t i = 0; i < nodes().size(); ++i)
                {
                    if (static_cast<int>(nodes()[i].item) != item ||
                        game.state.node_progress[i] < 90)
                    {
                        continue;
                    }
                    const float d = distance_xz(game.state.player, nodes()[i].position) +
                                    (nodes()[i].bootstrap ? 8 : 0);
                    if (d < distance &&
                        game.ground_height(nodes()[i].position.x, nodes()[i].position.z) > 0)
                    {
                        best = static_cast<int>(i);
                        distance = d;
                    }
                }
                if (best >= 0)
                {
                    if (navigate(game, nodes()[best].position, 100 + best, input))
                    {
                        input.held_mask = gizlet::button_bit(gizlet::Button::A);
                        if (game.collect_progress == 0)
                        {
                            input.pressed_mask = input.held_mask;
                        }
                    }
                }
                return input;
            }
            if (braces > 0 || wires > 0)
            {
                if (navigate(game, places()[0].position, 0, input))
                {
                    game.perform({CommandType::Craft, braces > 0 ? 0 : 1});
                }
                return input;
            }
            if (navigate(game, places()[place].position, place, input))
            {
                game.perform({stage_ == 0   ? CommandType::Shelter
                              : stage_ == 1 ? CommandType::Press
                                            : CommandType::Repair,
                              place});
            }
        }
        else if (stage_ < 10)
        {
            const int record = stage_ - 6;
            if ((game.state.read_records & (1u << record)) != 0)
            {
                ++stage_;
                waypoint_key_ = -999;
            }
            else if (navigate(game, records()[record].position, 500 + record, input))
            {
                game.perform({CommandType::ReadRecord, record});
            }
        }
        else
        {
            if (navigate(game, places()[5].position, 5, input))
            {
                game.perform({CommandType::Ending, 0});
                complete_ = game.state.ending_seen;
            }
        }
        return input;
    }
    bool complete() const
    {
        return complete_;
    }

  private:
    bool navigate(const Game &game, gizlet::Vec3 destination, int key, gizlet::Input &input)
    {
        if (waypoint_key_ != key)
        {
            waypoint_key_ = key;
            via_meadow_ = distance_xz(game.state.player, places()[1].position) > 7 &&
                          distance_xz(destination, places()[1].position) > 7;
        }
        if (via_meadow_ && distance_xz(game.state.player, places()[1].position) < 1)
        {
            via_meadow_ = false;
        }
        const auto point = via_meadow_ ? places()[1].position : destination;
        const float dx = point.x - game.state.player.x, dz = point.z - game.state.player.z;
        const float distance = std::hypot(dx, dz);
        if (distance < (via_meadow_ ? 1.0f : 0.8f))
        {
            return !via_meadow_;
        }
        const float yaw = game.state.camera_yaw;
        input.move_x = (dx * std::cos(yaw) - dz * std::sin(yaw)) / distance;
        input.move_y = (dx * std::sin(yaw) + dz * std::cos(yaw)) / distance;
        input.held_mask = gizlet::button_bit(gizlet::Button::B);
        return false;
    }
    int stage_{}, waypoint_key_{-999};
    bool via_meadow_{}, complete_{};
};

class App
{
  public:
    App(bool replay)
        : options(gizlet::run_options()), saves(save_enabled(options) && !replay),
          replay_enabled(replay || options.autoplay)
    {
    }

    bool init()
    {
        const auto began = Steady::now();
        game.chinese = gizlet::prefer_chinese();
        debug = options.debug_state != nullptr || replay_enabled;
        if (!debug || web_build())
        {
            saves.load(game);
        }
        if (replay_enabled)
        {
            game.new_game();
        }
        else if (options.debug_state && std::string_view(options.debug_state) == "play")
        {
            game.panel = Panel::None;
        }
        if (options.debug_state)
        {
            const std::string_view state_name{options.debug_state};
            if (const char *snapshot_path = gizlet::env_string("ENERGY_ISLAND_CAPTURE_SAVE"))
            {
                if (const auto snapshot = gizlet::save_read_text(snapshot_path))
                {
                    game.restore_snapshot(*snapshot);
                    game.panel = Panel::None;
                }
            }
            if (state_name == "map" || state_name == "energy")
            {
                game.panel = Panel::Journal;
                game.tab = state_name == "energy" ? 3 : 0;
            }
            else if (state_name == "workshop")
            {
                game.panel = Panel::Facility;
                game.target = {TargetKind::Place, 0};
                game.tab = 0;
                game.selection = 1;
            }
        }
        if (game.panel == Panel::Title && !game.has_save)
        {
            game.selection = 1;
        }
        gizlet::DisplayConfig config;
        config.title = game.chinese ? "能源岛：回澜" : "Energy Island: Returning Tides";
        config.width = options.window_width;
        config.height = options.window_height;
        target_fps = gizlet::env_int("ENERGY_ISLAND_TARGET_FPS", 30, 1, 1000);
        config.target_fps = target_fps;
        if (!display.open(config))
        {
            std::fprintf(stderr, "能源岛：无法打开显示\n");
            return false;
        }
        std::string font = gizlet::asset_path("assets/fonts/fallback.otf");
        gizlet::GfxConfig gfx_config;
        gfx_config.base_font_size = 24;
        const char *runtime_fonts = gizlet::env_string("GIZLET_FONT_DIR");
        if (!runtime_fonts ||
            !gizlet::file_exists(std::string{runtime_fonts} + "/GizletSans-Regular.ttf") ||
            web_build())
        {
            gfx_config.font_regular = font.c_str();
            gfx_config.font_bold = font.c_str();
        }
        if (!gfx.init(gfx_config) || !scene.init())
        {
            std::fprintf(stderr, "能源岛：字体或3D初始化失败\n");
            return false;
        }
        scene.prepare(game, display.width());
        if (!scene.ready())
        {
            std::fprintf(stderr, "能源岛：世界资源未就绪\n");
            return false;
        }
        scene.sync_geometry(game);
        gfx.preload_text(
            "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz · /+-()：，。已保存提交失败返回确认修复木料石潮晶支架导线缺少尚未完成余量",
            1);
        gfx.preload_text(game.chinese ? "能源岛：回澜" : "ENERGY ISLAND", 2.4f,
                         gizlet::FontWeight::Bold);
        for (const auto &place : places())
        {
            gfx.preload_text(place.zh);
            gfx.preload_text(place.en);
        }
        for (const auto &record : records())
        {
            gfx.preload_text(record.text_zh);
            gfx.preload_text(record.text_en);
        }
        Game sample = game;
        for (int i = static_cast<int>(Panel::Title); i <= static_cast<int>(Panel::Intro); ++i)
        {
            sample.panel = static_cast<Panel>(i);
            for (const auto &line : sample.panel_lines())
            {
                gfx.preload_text(line);
            }
        }
#if !defined(__EMSCRIPTEN__)
        init_audio();
#endif
        // 首次 GPU 绘制属于加载过程，完成后才开放输入与游戏时钟。
        display.begin_frame();
        scene.draw(game, gfx, input, display.width(), display.height(), 0, false);
        display.end_frame();
        clock.reset();
        startup_ms = std::chrono::duration<double, std::milli>(Steady::now() - began).count();
        return true;
    }

    bool frame()
    {
        const auto began = Steady::now();
#if !defined(__EMSCRIPTEN__)
        complete_save(false);
#endif
        display.begin_frame();
        const float delta = std::min(0.05f, gizlet::run_delta(options, clock));
        input.poll(clock.elapsed());
#if defined(__EMSCRIPTEN__)
        const bool active = platform_web_ready() && platform_web_active();
#else
        const bool active = display.focused() && !display.hidden();
#endif
        auto controls = input.input();
        scene.sync_geometry(game);
        if (replay_enabled)
        {
            controls = replay.next(game);
        }
        const Panel previous_panel = game.panel;
        const bool protected_before_start = saves.protected_save();
        Events events;
        if (active || replay_enabled)
        {
            if (was_inactive)
            {
                controls.pressed_mask = 0;
                controls.released_mask = 0;
                game.suspend_input();
            }
            events = game.update(controls, delta);
        }
        else
        {
            game.suspend_input();
        }
        was_inactive = !active;
        event_totals[0] += events.repair_started ? 1 : 0;
        event_totals[1] += events.warning ? 1 : 0;
        event_totals[2] += events.ambient_place >= 0 ? 1 : 0;
        event_totals[3] += events.ending ? 1 : 0;
        if (debug && (events.repair_started || events.warning || events.ambient_place >= 0))
        {
            std::printf(
                "{\"event\":\"feedback\",\"frame\":%d,\"game_seconds\":%.3f,\"repair_started\":%s,\"repair_place\":%d,\"repair_flash\":%.3f,\"warning\":%s,\"ambient_place\":%d}\n",
                frame_count, game.state.game_seconds, events.repair_started ? "true" : "false",
                game.repair_place, game.repair_flash, events.warning ? "true" : "false",
                events.ambient_place);
            std::fflush(stdout);
        }
        if (debug && controls.pressed_mask != 0)
        {
            std::printf(
                "{\"event\":\"input\",\"buttons\":%u,\"move_x\":%.3f,\"move_y\":%.3f,\"active\":%s,\"panel_before\":%d,\"panel_after\":%d,\"x\":%.3f,\"z\":%.3f,\"target_kind\":%d,\"target_index\":%d}\n",
                controls.pressed_mask, controls.move_x, controls.move_y, active ? "true" : "false",
                static_cast<int>(previous_panel), static_cast<int>(game.panel), game.state.player.x,
                game.state.player.z, static_cast<int>(game.target.kind), game.target.index);
            std::fflush(stdout);
        }
        if (saves.protected_save() && previous_panel == Panel::Title && game.panel == Panel::None)
        {
            game.panel = Panel::NewGame;
            game.selection = 0;
            game.save_requested = false;
        }
        if (previous_panel == Panel::NewGame && game.panel == Panel::None)
        {
#if !defined(__EMSCRIPTEN__)
            complete_save(true);
#endif
            saves.confirm_new_game();
        }
        const bool new_start =
            game.panel == Panel::None && game.state.generation == 0 &&
            ((previous_panel == Panel::Title && !game.has_save && !protected_before_start) ||
             previous_panel == Panel::NewGame);
        if (new_start)
        {
            game.panel = Panel::Intro;
            game.text_scroll = 0;
            play_started = true;
        }
        play_started |= game.panel == Panel::None;
        if (!active && was_active)
        {
            game.save_requested = true;
        }
        was_active = active;
        if (debug && active != logged_active)
        {
            std::printf("{\"event\":\"focus\",\"active\":%s,\"game_seconds\":%.3f}\n",
                        active ? "true" : "false", game.state.game_seconds);
            std::fflush(stdout);
            logged_active = active;
        }
        if ((controls.pressed_mask | controls.held_mask) != 0)
        {
            init_audio();
        }
#if defined(__EMSCRIPTEN__)
        const bool window_closed = false;
#else
        const bool window_closed = display.should_close();
#endif
        const bool manual_exit = game.quit_requested;
        const bool external_exit = stop_requested || window_closed ||
                                   (options.frames > 0 && frame_count + 1 >= options.frames) ||
                                   (replay_enabled && replay.complete());
        const bool return_title = previous_panel == Panel::Pause && game.panel == Panel::Title;
        bool quit = external_exit || manual_exit;
        if (quit && play_started)
        {
            game.save_requested = true;
        }
        const bool periodic = game.panel == Panel::None && clock.elapsed() - last_save > 10;
        const bool explicit_save = previous_panel == Panel::Pause && game.selection == 1 &&
                                   controls.pressed(gizlet::Button::A);
        if (!game.placement_blocked() && !game.placement_pending() &&
            (game.save_requested || periodic) &&
            (clock.elapsed() - last_attempt > 1 || quit || return_title || explicit_save))
        {
            bool attempted = true;
            bool success = true;
#if !defined(__EMSCRIPTEN__)
            if (!quit && !return_title && !explicit_save)
            {
                if (save_job.valid())
                {
                    attempted = false;
                }
                else
                {
                    // 只复制完整CPU状态；后台线程不接触游戏、输入或GPU。
                    try
                    {
                        Game snapshot = game;
                        save_job = std::async(std::launch::async,
                                              [this, snapshot = std::move(snapshot)]() mutable
                                              {
                                                  const bool ok = saves.save(snapshot);
                                                  return SaveCompletion{ok, snapshot.notice,
                                                                        snapshot.state.generation};
                                              });
                        game.save_requested = false;
                    }
                    catch (...)
                    {
                        success = false;
                        game.notice = game.chinese
                                          ? "保存线程未能启动，成果保留，可重试"
                                          : "Save worker unavailable. Progress kept; retry saving.";
                        game.notice_time = 6;
                        game.save_requested = true;
                    }
                }
            }
            else
            {
                complete_save(true);
                success = saves.save(game, explicit_save);
            }
#else
            success = saves.save(game, explicit_save);
#endif
            if (attempted && success)
            {
                last_save = clock.elapsed();
            }
            else if (attempted && play_started && (manual_exit || return_title) && !external_exit)
            {
                game.quit_requested = false;
                game.save_requested = false;
                game.panel = Panel::Pause;
                game.selection = 1;
                quit = false;
            }
            if (attempted)
            {
                last_attempt = clock.elapsed();
            }
        }
        run_audio(events, active && game.panel != Panel::Pause, delta);
        scene.draw(game, gfx, input, display.width(), display.height(),
                   static_cast<float>(clock.fps()), gizlet::env_flag("GIZLET_SDK_FPS"));
        if (quit && options.screenshot)
        {
            screenshot_ok = display.screenshot(options.screenshot);
        }
        display.end_frame();
        const double frame_ms =
            std::chrono::duration<double, std::milli>(Steady::now() - began).count();
        const auto bucket =
            static_cast<std::size_t>(std::clamp(std::ceil(frame_ms * 10), 0.0, 10000.0));
        ++frame_histogram[bucket];
        maximum_frame_ms = std::max(maximum_frame_ms, frame_ms);
        peak_calls = std::max(peak_calls, scene.draw_calls());
        peak_submitted_triangles = std::max(peak_submitted_triangles, scene.submitted_triangles());
        const auto camera_stats = scene.camera_stats();
        camera_queries += camera_stats.queries;
        camera_frame_queries_peak = std::max(camera_frame_queries_peak, camera_stats.queries);
        camera_nodes_peak = std::max(camera_nodes_peak, camera_stats.nodes);
        camera_triangles_peak = std::max(camera_triangles_peak, camera_stats.triangles);
        camera_query_us_peak = std::max(camera_query_us_peak, camera_stats.query_us);
        const auto &character = game.character_stats;
        character_queries += character.queries;
        character_nodes_peak = std::max(character_nodes_peak, character.nodes);
        character_triangles_peak = std::max(character_triangles_peak, character.triangles);
        character_query_us_peak = std::max(character_query_us_peak, character.query_us);
        character_contacts += character.contacts;
        character_escapes += character.escapes;
        character_fallbacks += character.fallback;
        ++frame_count;
        if (quit)
        {
            if (const char *path = gizlet::env_string("ENERGY_ISLAND_STATE_OUT"))
            {
                gizlet::save_write_text(path, game.encode_snapshot());
            }
            report();
        }
        return quit;
    }

    Game game;
    bool debug{}, screenshot_ok{true};

    std::string camera_debug() const
    {
        if (!debug)
        {
            return {};
        }
        const auto view = scene.camera_view();
        const auto stats = scene.camera_stats();
        char buffer[512];
        std::snprintf(
            buffer, sizeof(buffer),
            "{\"eye\":[%.6f,%.6f,%.6f],\"target\":[%.6f,%.6f,%.6f],\"framed\":%s,\"blocked\":%s,\"queries\":%zu,\"nodes\":%zu,\"triangles\":%zu}",
            view.eye.x, view.eye.y, view.eye.z, view.target.x, view.target.y, view.target.z,
            view.framed ? "true" : "false", view.blocked ? "true" : "false", stats.queries,
            stats.nodes, stats.triangles);
        return buffer;
    }

  private:
#if !defined(__EMSCRIPTEN__)
    struct SaveCompletion
    {
        bool success;
        std::string notice;
        std::uint64_t generation;
    };
    void complete_save(bool wait)
    {
        if (!save_job.valid() ||
            (!wait && save_job.wait_for(std::chrono::seconds{0}) != std::future_status::ready))
        {
            return;
        }
        SaveCompletion result{false,
                              game.chinese ? "保存失败，成果仍在内存；可重试"
                                           : "Save failed. Progress kept in memory; retry saving.",
                              game.state.generation};
        try
        {
            result = save_job.get();
        }
        catch (...)
        {
            // 后台异常转为可重试失败，不改当前完整游戏状态。
        }
        if (result.success)
        {
            game.has_save = true;
            // 新事务在保存期间成立时保持请求，不能用旧完成清掉新代。
            if (game.state.generation != result.generation)
            {
                game.save_requested = true;
            }
        }
        else
        {
            game.notice = result.notice;
            game.notice_time = 6;
            game.save_requested = true;
        }
    }
#endif
    static constexpr bool web_build()
    {
#if defined(__EMSCRIPTEN__)
        return true;
#else
        return false;
#endif
    }
    static bool save_enabled(const gizlet::RunOptions &options)
    {
        return gizlet::env_flag("ENERGY_ISLAND_TEST_SAVE") ||
               (!options.autoplay && (options.persist_saves || web_build()));
    }
    void init_audio()
    {
        if (audio_attempted || !options.audio)
        {
            return;
        }
        audio_attempted = true;
        if (!audio.open())
        {
            return;
        }
        audio_ok = true;
        const auto load = [&](std::string_view name, gizlet::Music &music)
        {
            const auto path = gizlet::asset_path(std::string{"assets/"} + std::string{name});
            audio_ok &= audio.load_music(path.c_str(), music);
            music.set_loop(true);
        };
        load("music-explore.wav", music[0]);
        load("music-restored.wav", music[1]);
        load("sea.wav", sea);
        constexpr std::array<std::string_view, 12> names{"collect", "craft", "repair",  "hurt",
                                                         "rescue",  "step",  "ui",      "garden",
                                                         "wind",    "tide",  "warning", "ending"};
        for (std::size_t i = 0; i < names.size(); ++i)
        {
            const auto path =
                gizlet::asset_path(std::string{"assets/sfx-"} + std::string{names[i]} + ".wav");
            audio_ok &= audio.load_sound(path.c_str(), sounds[i]);
        }
        if (!audio_ok)
        {
            return;
        }
        bool restored = false;
        for (int i = 2; i <= 4; ++i)
        {
            restored |= game.state.places[i].repaired;
        }
        music_index = restored ? 1 : 0;
        music[music_index].play();
        sea.play();
        sea.set_volume(0.18f);
    }

    void run_audio(const Events &events, bool active, float delta)
    {
        if (!audio_ok)
        {
            return;
        }
        audio.set_master_volume(game.state.muted ? 0.0f : 0.75f);
        if (!active && !audio_paused)
        {
            for (auto &track : music)
            {
                track.pause();
            }
            sea.pause();
            audio.flush();
            for (auto &sound : sounds)
            {
                sound.stop();
            }
        }
        else if (active && audio_paused)
        {
            music[music_index].resume();
            if (crossfade > 0)
            {
                music[1 - music_index].resume();
            }
            sea.resume();
        }
        audio_paused = !active;
        if (active)
        {
            bool restored = false;
            for (int i = 2; i <= 4; ++i)
            {
                restored |= game.state.places[i].repaired;
            }
            if (restored && music_index == 0)
            {
                music_index = 1;
                music[1].play();
                music[1].seek(std::fmod(game.state.game_seconds,
                                        music[1].length() > 0 ? music[1].length() : 26.67f));
                crossfade = 2;
            }
            crossfade = std::max(0.0f, crossfade - delta);
            music[music_index].set_volume(0.25f * (1 - crossfade / 2));
            music[music_index].update();
            if (crossfade > 0)
            {
                music[0].set_volume(0.25f * crossfade / 2);
                music[0].update();
            }
            else if (music_index == 1 && music[0].playing())
            {
                music[0].stop();
            }
            sea.update();
            // 成功音与首次可见修复同步；重要声音让脚步和地方声暂时退后。
            const bool important = events.repair_started || events.warning || events.ending;
            if (important)
            {
                for (const int index : {5, 7, 8, 9})
                {
                    sounds[index].stop();
                }
            }
            const std::array<bool, 6> flags{events.collected, events.crafted, events.repair_started,
                                            events.hurt,      events.rescued, events.step};
            for (std::size_t i = 0; i < flags.size(); ++i)
            {
                if (flags[i] && !(important && i == 5))
                {
                    sounds[i].play(i == 5 ? 0.12f : 0.45f);
                }
            }
            if (events.warning)
            {
                sounds[10].play(0.5f);
            }
            if (events.ending)
            {
                sounds[11].play(0.45f);
            }
            if (!important && events.ambient_place >= 2 && events.ambient_place <= 4)
            {
                const float distance =
                    distance_xz(game.state.player, places()[events.ambient_place].position);
                const float gain = 0.14f * std::clamp(1 - distance / 14, 0.0f, 1.0f);
                sounds[events.ambient_place + 5].play(gain);
            }
        }
        audio.update();
    }

    void report()
    {
        const auto percentile = [&](double p)
        {
            std::uint64_t cumulative = 0;
            const auto threshold = static_cast<std::uint64_t>(std::ceil(p * frame_count));
            for (std::size_t i = 0; i < frame_histogram.size(); ++i)
            {
                cumulative += frame_histogram[i];
                if (cumulative >= threshold)
                {
                    return static_cast<double>(i) * 0.1;
                }
            }
            return 0.0;
        };
        long rss_kib = 0;
#if !defined(__EMSCRIPTEN__)
        struct rusage usage{};
        if (getrusage(RUSAGE_SELF, &usage) == 0)
        {
            rss_kib = usage.ru_maxrss;
        }
#endif
        std::printf(
            "{\"event\":\"feedback_totals\",\"repair_started\":%d,\"warning\":%d,\"ambient\":%d,\"ending\":%d}\n",
            event_totals[0], event_totals[1], event_totals[2], event_totals[3]);
        const auto view = scene.camera_view();
        std::printf(
            "{\"event\":\"character_totals\",\"scope\":\"dynamic_movement\",\"queries\":%zu,\"nodes_peak\":%zu,\"triangles_peak\":%zu,\"query_us_peak\":%.3f,\"contacts\":%zu,\"escapes\":%zu,\"fallbacks\":%zu}\n",
            character_queries, character_nodes_peak, character_triangles_peak,
            character_query_us_peak, character_contacts, character_escapes, character_fallbacks);
        std::printf(
            "{\"event\":\"camera_totals\",\"queries\":%zu,\"frame_queries_peak\":%zu,\"nodes_peak\":%zu,\"triangles_peak\":%zu,\"query_us_peak\":%.3f,\"eye\":[%.6f,%.6f,%.6f],\"target\":[%.6f,%.6f,%.6f],\"framed\":%s,\"blocked\":%s}\n",
            camera_queries, camera_frame_queries_peak, camera_nodes_peak, camera_triangles_peak,
            camera_query_us_peak, view.eye.x, view.eye.y, view.eye.z, view.target.x, view.target.y,
            view.target.z, view.framed ? "true" : "false", view.blocked ? "true" : "false");
        std::printf(
            "{\"version\":\"%s\",\"target_fps\":%d,\"fixed_delta_ms\":%d,\"frames\":%d,\"startup_ms\":%.3f,\"p50_ms\":%.3f,\"p95_ms\":%.3f,\"p99_ms\":%.3f,\"max_ms\":%.3f,\"max_rss_kib\":%ld,\"peak_draw_calls\":%d,\"triangles\":%d,\"peak_submitted_triangles\":%d,\"model_distance\":34,\"resource_distance\":28,\"world_digest\":\"%016llx\",\"audio_ok\":%s,\"generation\":%llu,\"replay_complete\":%s,\"screenshot_ok\":%s}\n",
            ENERGY_ISLAND_VERSION, target_fps, options.fixed_delta_ms, frame_count, startup_ms,
            percentile(0.5), percentile(0.95), percentile(0.99), maximum_frame_ms, rss_kib,
            peak_calls, scene.triangles(), peak_submitted_triangles,
            static_cast<unsigned long long>(scene.world_digest()), audio_ok ? "true" : "false",
            static_cast<unsigned long long>(game.state.generation),
            replay.complete() ? "true" : "false", screenshot_ok ? "true" : "false");
    }

    gizlet::RunOptions options;
    gizlet::Display display;
    gizlet::InputDevice input;
    gizlet::Gfx gfx;
    Scene scene;
    Saves saves;
    Replay replay;
    gizlet::Clock clock;
    gizlet::Audio audio;
    std::array<gizlet::Music, 2> music;
    gizlet::Music sea;
    std::array<gizlet::Sound, 12> sounds;
    bool replay_enabled{}, was_inactive{}, was_active{true}, logged_active{true}, play_started{},
        audio_attempted{}, audio_ok{}, audio_paused{};
    int frame_count{}, peak_calls{}, music_index{}, target_fps{30};
    int peak_submitted_triangles{};
    std::size_t camera_queries{}, camera_frame_queries_peak{}, camera_nodes_peak{},
        camera_triangles_peak{};
    double camera_query_us_peak{};
    std::size_t character_queries{}, character_nodes_peak{}, character_triangles_peak{};
    std::size_t character_contacts{}, character_escapes{}, character_fallbacks{};
    double character_query_us_peak{};
    float crossfade{};
    double startup_ms{}, last_save{}, last_attempt{-2}, maximum_frame_ms{};
    std::array<std::uint64_t, 10001> frame_histogram{};
    std::array<int, 4> event_totals{};
#if !defined(__EMSCRIPTEN__)
    // 最后析构，先等待后台保存完成，才释放其引用的Saves。
    std::future<SaveCompletion> save_job;
#endif
};

std::unique_ptr<App> app;
} // namespace
} // namespace energy_island

#if defined(__EMSCRIPTEN__)
extern "C" EMSCRIPTEN_KEEPALIVE const char *energy_island_debug_camera()
{
    static std::string result;
    result = energy_island::app ? energy_island::app->camera_debug() : "";
    return result.c_str();
}
extern "C" EMSCRIPTEN_KEEPALIVE const char *energy_island_debug_snapshot()
{
    static std::string snapshot;
    snapshot = energy_island::app && energy_island::app->debug
                   ? energy_island::app->game.encode_snapshot()
                   : "";
    return snapshot.c_str();
}
extern "C" EMSCRIPTEN_KEEPALIVE int energy_island_debug_command(int type, int index)
{
    if (!energy_island::app || !energy_island::app->debug || type < 0 ||
        type > static_cast<int>(energy_island::CommandType::Ending))
    {
        return 0;
    }
    return energy_island::app->game.perform({static_cast<energy_island::CommandType>(type), index});
}
extern "C" EMSCRIPTEN_KEEPALIVE int energy_island_debug_load(const char *snapshot)
{
    if (!energy_island::app || !energy_island::app->debug || !snapshot)
    {
        return -1;
    }
    return static_cast<int>(energy_island::app->game.restore_snapshot(snapshot));
}
#endif

int main(int argc, char **argv)
{
    bool replay = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view argument{argv[i]};
        if (argument == "--self-test")
        {
            return energy_island::game_self_test() ? 0 : 1;
        }
        if (argument == "--version")
        {
            std::printf("energy-island %s\n", ENERGY_ISLAND_VERSION);
            return 0;
        }
        if (argument == "--replay")
        {
            replay = true;
        }
        else if (argument == "--help")
        {
            std::printf(
                "能源岛：回澜 [--self-test|--version|--replay]\n使用官方输入；GIZLET_SDK_FRAMES/WINDOW/SCREENSHOT/AUDIO 控制验证运行。\n");
            return 0;
        }
        else
        {
            std::fprintf(stderr, "未知参数：%s\n", argv[i]);
            return 2;
        }
    }
    std::signal(SIGTERM, energy_island::stop_signal);
    std::signal(SIGINT, energy_island::stop_signal);
    energy_island::app = std::make_unique<energy_island::App>(replay);
    if (!energy_island::app->init())
    {
        return 1;
    }
#if defined(__EMSCRIPTEN__)
    emscripten_set_main_loop_arg(
        [](void *)
        {
            if (energy_island::app->frame())
            {
                emscripten_cancel_main_loop();
            }
        },
        nullptr, 0, 1);
#else
    while (!energy_island::app->frame())
    {
    }
    const int result = energy_island::app->screenshot_ok ? 0 : 1;
    energy_island::app.reset();
    return result;
#endif
}
