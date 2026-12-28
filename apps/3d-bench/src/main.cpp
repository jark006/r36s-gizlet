#include "benchmark.hpp"
#include "scene.hpp"
#include "limit.hpp"

#include "gizlet/gizlet.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <string_view>

#if defined(GIZLET_DEVICE_BUILD)
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

#ifndef BENCH_VERSION
#define BENCH_VERSION "dev"
#endif

namespace {

volatile std::sig_atomic_t stop_requested = 0;

void handle_stop(int)
{
    stop_requested = 1;
}

// 测量期间申请系统电源租约，完成或取消后释放。
class PowerLease
{
public:
    ~PowerLease() { set_active(false); }

    void set_active(bool active)
    {
        if (active == active_)
        {
            return;
        }
        active_ = active;
#if defined(GIZLET_DEVICE_BUILD)
        if (!active)
        {
            if (fd_ >= 0)
            {
                close(fd_);
                fd_ = -1;
            }
            return;
        }
        fd_ = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (fd_ < 0)
        {
            return;
        }
        sockaddr_un address{};
        address.sun_family = AF_UNIX;
        const std::string path = "/run/gizlet/power.sock";
        path.copy(address.sun_path, sizeof(address.sun_path) - 1);
        if (connect(fd_, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0 ||
            send(fd_, "awake\n", 6, MSG_NOSIGNAL) != 6)
        {
            close(fd_);
            fd_ = -1;
        }
#endif
    }

private:
    bool active_{};
#if defined(GIZLET_DEVICE_BUILD)
    int fd_{-1};
#endif
};

void usage(const char *program)
{
    std::printf("用法：%s [--self-test] [--version] [--preview] [--exit]\n"
                "  --seconds N  每档采样时间，默认 5 秒\n"
                "  --warmup N   每档预热时间，默认 2 秒\n"
                "  --scale N    3D 分辨率倍率，0.25..1，默认 1\n"
                "  --preview    只预览，按 A 启动测试\n"
                "  --exit       完成测试后退出\n"
                "  --limit      合批极限测试（默认）\n"
                "  --compare    四档合批 / 逐物体对比\n"
                "  --steps LIST 合批密度，如 1,2,4,8,16,32，最多 8 档\n"
                "结果和截图写入 GIZLET_SAVE_DIR。\n", program);
}

bool parse_number(const char *text, double minimum, double maximum, double &value)
{
    char *end = nullptr;
    const double number = std::strtod(text, &end);
    if (end == text || *end != '\0' || !std::isfinite(number) || number < minimum || number > maximum)
    {
        return false;
    }
    value = number;
    return true;
}

std::string gpu_renderer()
{
    using GetString = const unsigned char *(*)(unsigned int);
    for (const char *library : {"libGLESv2.so.2", "libGL.so.1"})
    {
        void *handle = dlopen(library, RTLD_LAZY | RTLD_LOCAL);
        if (handle == nullptr)
        {
            continue;
        }
        const auto get_string = reinterpret_cast<GetString>(dlsym(handle, "glGetString"));
        const auto *renderer = get_string != nullptr ? get_string(0x1f01) : nullptr;
        const std::string name = renderer != nullptr ? reinterpret_cast<const char *>(renderer) : "";
        dlclose(handle);
        if (!name.empty())
        {
            return name;
        }
    }
    return "unknown";
}

} // namespace

int main(int argc, char **argv)
{
    double duration = 5.0;
    double warmup = 2.0;
    double scale = 1.0;
    bool exit_after = false;
    bool running = true;
    bool limit_mode = true;
    if (const auto config = gizlet::save_read_text(gizlet::save_path("limit-scale.txt")))
    {
        std::string value = *config;
        while (!value.empty() && (value.back() == '\n' || value.back() == '\r' || value.back() == ' '))
        {
            value.pop_back();
        }
        if (!parse_number(value.c_str(), 0.25, 1.0, scale))
        {
            std::fprintf(stderr, "limit-scale.txt 参数无效\n");
            return 2;
        }
    }
    std::vector<double> limit_steps{1, 2, 4, 8, 16, 32};
    if (const auto config = gizlet::save_read_text(gizlet::save_path("limit-steps.txt")))
    {
        limit_steps = bench::parse_limit_steps(*config);
        if (limit_steps.empty())
        {
            std::fprintf(stderr, "limit-steps.txt 档位无效\n");
            return 2;
        }
    }
    for (int index = 1; index < argc; ++index)
    {
        const std::string_view argument{argv[index]};
        if (argument == "--self-test")
        {
            return bench::self_test() ? 0 : 1;
        }
        if (argument == "--version")
        {
            std::printf("3d-bench %s\n", BENCH_VERSION);
            return 0;
        }
        if (argument == "--help" || argument == "-h")
        {
            usage(argv[0]);
            return 0;
        }
        if (argument == "--preview")
        {
            running = false;
            limit_mode = false;
        }
        else if (argument == "--compare")
        {
            limit_mode = false;
        }
        else if (argument == "--limit")
        {
            limit_mode = true;
        }
        else if (argument == "--steps")
        {
            if (index + 1 >= argc || (limit_steps = bench::parse_limit_steps(argv[++index])).empty())
            {
                std::fprintf(stderr, "合批密度参数无效\n");
                return 2;
            }
        }
        else if (argument == "--exit")
        {
            exit_after = true;
        }
        else if (argument == "--seconds" || argument == "--warmup" || argument == "--scale")
        {
            double &value = argument == "--seconds" ? duration : (argument == "--warmup" ? warmup : scale);
            const double minimum = argument == "--seconds" ? 0.1 : (argument == "--scale" ? 0.25 : 0.0);
            const double maximum = argument == "--scale" ? 1.0 : 60.0;
            if (index + 1 >= argc || !parse_number(argv[++index], minimum, maximum, value))
            {
                std::fprintf(stderr, "参数无效：%.*s\n", static_cast<int>(argument.size()), argument.data());
                return 2;
            }
        }
        else
        {
            usage(argv[0]);
            return 2;
        }
    }
    std::signal(SIGTERM, handle_stop);
    std::signal(SIGINT, handle_stop);
    PowerLease power;
    power.set_active(running);

    const auto options = gizlet::run_options();
    gizlet::Display display;
    if (!display.open({.title = "3D 性能测试", .width = options.window_width,
                       .height = options.window_height, .vsync = false, .target_fps = 60}))
    {
        std::fprintf(stderr, "无法初始化显示\n");
        return 1;
    }
    // SDK 的 Display 将非正 target_fps 回退为 60，明确调用 raylib 关闭软件限帧。
    // DRM/EGL 仍可能按面板刷新率等待，所以记录的是实际完整帧吞吐。
    SetTargetFPS(0);
    const std::string gpu = gpu_renderer();
    if (!gizlet::save_write_text(gizlet::save_path("run-info.txt"), "GPU: " + gpu + "\n"))
    {
        std::fprintf(stderr, "无法创建测试结果目录\n");
        return 1;
    }
    std::printf("GPU：%s，屏幕：%dx%d，3D 倍率：%.2f\n", gpu.c_str(),
                display.render_width(), display.render_height(), scale);
    std::fflush(stdout);

    gizlet::Gfx gfx;
    bench::Scene scene;
    if (!gfx.init() || !scene.init(std::max(1, static_cast<int>(display.render_width() * scale)),
                                   std::max(1, static_cast<int>(display.render_height() * scale)), limit_mode))
    {
        std::fprintf(stderr, "无法初始化字体或 3D 场景\n");
        return 1;
    }
    const std::string text = gizlet::prefer_chinese()
        ? "3D 性能测试极限档位逐物体合批提交三角形次绘制预热中测量中取消退出测试完成平均结果已保存到失败请查看日志重测预览负载模式"
        : "3D BENCH Load Individual Batched tris draws Warming up Measuring cancel exit Benchmark complete Avg Saved to results.json Save failed check log test preview mode";
    for (const float size : {0.8f, 0.85f, 0.9f, 1.05f, 1.15f, 1.3f})
    {
        gfx.preload_text(text + "0123456789.% /-:FPSmsP95ABXYLRFN", size);
        gfx.preload_text(text + "0123456789.% /-:FPSmsP95ABXYLRFN", size, gizlet::FontWeight::Bold);
    }

    if (limit_mode)
    {
        return bench::run_limit({.steps = limit_steps, .warmup = warmup, .duration = duration,
                                 .exit_after = exit_after}, options, display, gfx, scene, gpu,
                                [&power](bool active) { power.set_active(active); }, stop_requested);
    }

    gizlet::InputDevice input_device;
    bench::StageTimer timer{warmup, duration};
    std::vector<bench::Result> results;
    results.reserve(bench::kStageCount);
    int stage = 0;
    int preview_load = 0;
    bool preview_individual = false;
    bool summary = false;
    bool summary_screenshot = false;
    bool saved = false;
    bool screenshots_ok = true;
    bool report_failed = false;
    double camera_time = 0.0;
    double smoothed_ms = 16.67;
    float yaw = 0.0f;
    float elevation = 20.0f;
    int frames = 0;
    double previous_seconds = 1.0 / 60.0;
    using SteadyClock = std::chrono::steady_clock;
    const auto start_time = SteadyClock::now();
    while (!stop_requested && !display.should_close())
    {
        const auto frame_start = SteadyClock::now();
        display.begin_frame();
        input_device.poll(std::chrono::duration<double>(frame_start - start_time).count());
        const auto &input = input_device.input();
        bool changed = false;
        bool capture_preview = false;
        if (gizlet::action_pressed(input, gizlet::Action::Quit))
        {
            display.end_frame();
            break;
        }
        if (running && gizlet::action_pressed(input, gizlet::Action::Back))
        {
            running = false;
            summary = false;
            changed = true;
        }
        else if (!running && gizlet::action_pressed(input, gizlet::Action::Confirm))
        {
            running = true;
            summary = false;
            saved = false;
            summary_screenshot = false;
            stage = 0;
            camera_time = 0.0;
            yaw = 0.0f;
            elevation = 20.0f;
            results.clear();
            timer.reset();
            changed = true;
        }
        else if (!running)
        {
            if (gizlet::action_pressed(input, gizlet::Action::Back))
            {
                summary = false;
            }
            if (input.pressed(gizlet::Button::L1) || input.pressed(gizlet::Button::R1))
            {
                preview_load = (preview_load + (input.pressed(gizlet::Button::R1) ? 1 : 3)) % bench::kLoadCount;
                summary = false;
            }
            if (input.pressed(gizlet::Button::X))
            {
                preview_individual = !preview_individual;
                summary = false;
            }
            capture_preview = input.pressed(gizlet::Button::Y);
            yaw += input.move_x * static_cast<float>(previous_seconds);
            elevation = std::clamp(elevation + input.move_y * static_cast<float>(previous_seconds) * 8.0f,
                                   8.0f, 30.0f);
        }
        const int target_width = std::max(1, static_cast<int>(display.render_width() * scale));
        power.set_active(running);
        const int target_height = std::max(1, static_cast<int>(display.render_height() * scale));
        if (target_width != scene.width() || target_height != scene.height())
        {
            if (!scene.resize(target_width, target_height))
            {
                return 1;
            }
            // 窗口尺寸变化后原先的样本不再可比，重新开始整轮。
            if (running)
            {
                stage = 0;
                results.clear();
                timer.reset();
                camera_time = 0.0;
            }
            changed = true;
        }
        const bench::Hud hud{.load = running ? stage / 2 : preview_load,
                              .individual = running ? stage % 2 != 0 : preview_individual,
                              .running = running, .warming = timer.warming_up(),
                              .summary = summary, .saved = saved,
                              .fps = 1000.0 / smoothed_ms, .milliseconds = smoothed_ms,
                              .progress = timer.progress(),
                              .confirm_label = input_device.button_label(gizlet::Button::A),
                              .back_label = input_device.button_label(gizlet::Button::B),
                              .results = &results};
        scene.draw(gfx, hud, camera_time, yaw, elevation);
        if (capture_preview)
        {
            const auto path = gizlet::save_path("preview.png").string();
            screenshots_ok = display.screenshot(path.c_str()) && screenshots_ok;
        }
        const bool last_frame = options.frames > 0 && frames + 1 >= options.frames;
        if (last_frame && options.screenshot != nullptr)
        {
            screenshots_ok = display.screenshot(options.screenshot) && screenshots_ok;
        }
        if (summary && !summary_screenshot)
        {
            const auto path = gizlet::save_path("summary.png").string();
            screenshots_ok = display.screenshot(path.c_str()) && screenshots_ok;
            summary_screenshot = true;
        }
        if (summary && exit_after)
        {
            display.end_frame();
            break;
        }
        display.end_frame();
        const double seconds = std::chrono::duration<double>(SteadyClock::now() - frame_start).count();
        previous_seconds = seconds;
        smoothed_ms = smoothed_ms * 0.9 + seconds * 100.0;
        camera_time += seconds;
        ++frames;
        if (running && !changed && !last_frame && timer.add_frame(seconds))
        {
            const bench::Result result{stage / 2, stage % 2 != 0, scene.draw_calls(), timer.stats()};
            results.push_back(result);
            std::printf("档位 %d %s：%.2f FPS，1%% low %.2f，P95 %.2fms，%d 三角形，%d 次绘制\n",
                        result.load + 1, result.individual ? "逐物体" : "合批",
                        result.stats.fps, result.stats.low_fps, result.stats.p95_ms,
                        bench::triangle_count(result.load), result.draws);
            std::fflush(stdout);
            // 已结束采样，截图与写盘不会混入性能数据；下一档重新预热。
            display.begin_frame();
            scene.draw(gfx, hud, camera_time, yaw, elevation);
            const auto screenshot = gizlet::save_path("scene-" + std::to_string(stage + 1) + ".png").string();
            screenshots_ok = display.screenshot(screenshot.c_str()) && screenshots_ok;
            display.end_frame();
            ++stage;
            timer.reset();
            camera_time = 0.0;
            if (stage == bench::kStageCount)
            {
                running = false;
                summary = true;
                preview_load = 1;
                preview_individual = false;
                const auto report = bench::results_json(results, display.render_width(), display.render_height(),
                                                        scene.width(), scene.height(), warmup, duration, gpu);
                saved = gizlet::save_write_text(gizlet::save_path("results.json"), report);
                report_failed = !saved;
                std::printf("结果%s：%s\n", saved ? "已保存" : "保存失败",
                            gizlet::save_path("results.json").c_str());
                std::fflush(stdout);
            }
        }
        if (last_frame)
        {
            break;
        }
    }
    return screenshots_ok && !report_failed ? 0 : 1;
}
