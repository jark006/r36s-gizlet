#include "limit.hpp"

#include "gizlet/gizlet.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>

namespace bench {

int run_limit(const LimitOptions &options, const gizlet::RunOptions &run_options,
               gizlet::Display &display, gizlet::Gfx &gfx, Scene &scene,
               const std::string &gpu, const std::function<void(bool)> &set_power,
               const volatile std::sig_atomic_t &stop_requested)
{
    StageTimer timer{options.warmup, options.duration};
    std::vector<Result> results;
    results.reserve(options.steps.size());
    gizlet::InputDevice input;
    using Clock = std::chrono::steady_clock;
    const auto origin = Clock::now();
    bool running = true;
    bool saved = false;
    bool summary_capture = false;
    bool screenshot_ok = true;
    int stage = 0;
    int frames = 0;
    double camera_time = 0.0;
    double smoothed_ms = 16.67;
    double rendered_density = options.steps.front();
    std::string stop_reason = "running";
    Telemetry telemetry_start;

    const auto save_report = [&]
    {
        auto report = results_json(results, display.render_width(), display.render_height(),
                                    scene.width(), scene.height(), options.warmup, options.duration, gpu);
        if (results.empty())
        {
            const auto position = report.find("\"comparison\"");
            report.replace(position, 12, "\"batched-limit\"");
        }
        report.insert(2, "  \"stop_reason\": \"" + stop_reason + "\",\n");
        saved = gizlet::save_write_text(gizlet::save_path("limit-results.json"), report);
    };
    const auto prepare = [&]
    {
        const bool ok = scene.set_limit_load(options.steps[static_cast<std::size_t>(stage)]);
        if (ok)
        {
            rendered_density = options.steps[static_cast<std::size_t>(stage)];
            timer.reset();
            camera_time = 0.0;
            telemetry_start = read_telemetry();
            std::printf("合批极限：开始 %d 三角形，密度 %.3f\n", limit_triangle_count(rendered_density),
                        rendered_density);
            std::fflush(stdout);
        }
        return ok;
    };
    const auto completion_label = [&]() -> const char *
    {
        const bool chinese = gizlet::prefer_chinese();
        if (stop_reason == "memory_budget")
        {
            return chinese ? "内存预算停止" : "Memory budget reached";
        }
        if (stop_reason == "fps_below_12")
        {
            return chinese ? "低于 12 FPS 停止" : "Stopped below 12 FPS";
        }
        if (stop_reason == "cancelled")
        {
            return chinese ? "测试已取消" : "Cancelled";
        }
        return chinese ? "测试完成" : "Complete";
    };
    const auto finish = [&]
    {
        running = false;
        if (stop_reason == "running")
        {
            stop_reason = "completed";
        }
        save_report();
        // 结束测量后回到低负载场景，便于操作结果页。
        scene.set_limit_load(1.0);
        rendered_density = 1.0;
        set_power(false);
        std::printf("合批测试完成：%s，结果%s\n", stop_reason.c_str(), saved ? "已保存" : "保存失败");
        std::fflush(stdout);
    };
    if (!prepare())
    {
        stop_reason = "memory_budget";
        finish();
    }
    while (!stop_requested && !display.should_close())
    {
        const auto begin = Clock::now();
        display.begin_frame();
        input.poll(std::chrono::duration<double>(begin - origin).count());
        const auto &buttons = input.input();
        if (gizlet::action_pressed(buttons, gizlet::Action::Quit))
        {
            display.end_frame();
            break;
        }
        if (running && gizlet::action_pressed(buttons, gizlet::Action::Back))
        {
            display.end_frame();
            stop_reason = "cancelled";
            finish();
            continue;
        }
        if (!running && gizlet::action_pressed(buttons, gizlet::Action::Confirm))
        {
            display.end_frame();
            results.clear();
            stage = 0;
            running = true;
            summary_capture = false;
            saved = false;
            stop_reason = "running";
            set_power(true);
            if (!prepare())
            {
                stop_reason = "memory_budget";
                finish();
            }
            continue;
        }
        const Hud hud{.load = kLoadCount - 1, .running = running, .warming = timer.warming_up(),
                      .summary = !running, .saved = saved, .limit = true,
                      .triangles = limit_triangle_count(rendered_density), .stage = stage,
                      .stage_count = static_cast<int>(options.steps.size()),
                      .fps = 1000.0 / smoothed_ms, .milliseconds = smoothed_ms,
                      .progress = timer.progress(),
                      .confirm_label = input.button_label(gizlet::Button::A),
                      .back_label = input.button_label(gizlet::Button::B),
                      .completion_label = completion_label(), .results = &results};
        scene.draw(gfx, hud, camera_time, 0.0f, 20.0f);
        const bool last_frame = run_options.frames > 0 && frames + 1 >= run_options.frames;
        if (last_frame && run_options.screenshot != nullptr)
        {
            screenshot_ok = display.screenshot(run_options.screenshot) && screenshot_ok;
        }
        if ((!running && !summary_capture) || (!running && buttons.pressed(gizlet::Button::Y)))
        {
            const auto path = gizlet::save_path("limit-summary.png").string();
            screenshot_ok = display.screenshot(path.c_str()) && screenshot_ok;
            summary_capture = true;
        }
        display.end_frame();
        const double seconds = std::chrono::duration<double>(Clock::now() - begin).count();
        camera_time += seconds;
        smoothed_ms = smoothed_ms * 0.9 + seconds * 100.0;
        ++frames;
        if (last_frame || (!running && options.exit_after))
        {
            break;
        }
        if (!running)
        {
            continue;
        }
        const bool warming = timer.warming_up();
        const bool completed = timer.add_frame(seconds);
        if (warming && !timer.warming_up())
        {
            telemetry_start = read_telemetry();
        }
        if (!completed)
        {
            continue;
        }
        const auto telemetry_end = read_telemetry();
        results.push_back({.load = kLoadCount - 1, .draws = scene.draw_calls(), .stats = timer.stats(),
                           .triangles = limit_triangle_count(rendered_density), .density = rendered_density,
                           .start = telemetry_start, .end = telemetry_end});
        const auto &result = results.back();
        std::printf("合批 %d 三角形：%.2f FPS，1%% low %.2f，P95 %.2fms，GPU %d MHz，温度 %.1f°C\n",
                    result.triangles, result.stats.fps, result.stats.low_fps, result.stats.p95_ms,
                    result.end.gpu_hz / 1000000, result.end.temperature / 1000.0);
        std::fflush(stdout);
        save_report();
        // 截图与下一档生成均在采样完成之后，下一档单独预热。
        display.begin_frame();
        scene.draw(gfx, hud, camera_time, 0.0f, 20.0f);
        const auto path = gizlet::save_path("limit-scene-" + std::to_string(stage + 1) + ".png").string();
        screenshot_ok = display.screenshot(path.c_str()) && screenshot_ok;
        display.end_frame();
        ++stage;
        if (stage == static_cast<int>(options.steps.size()))
        {
            finish();
        }
        else if (result.stats.fps < 12.0)
        {
            stop_reason = "fps_below_12";
            finish();
        }
        else if (!prepare())
        {
            stop_reason = "memory_budget";
            finish();
        }
    }
    if (running && !results.empty())
    {
        stop_reason = "interrupted";
        save_report();
    }
    set_power(false);
    return screenshot_ok && (results.empty() || saved) ? 0 : 1;
}

} // namespace bench
