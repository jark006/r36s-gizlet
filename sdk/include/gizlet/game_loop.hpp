#pragma once

#include "gizlet/clock.hpp"
#include "gizlet/display.hpp"
#include "gizlet/input.hpp"

#include <cstdio>

namespace gizlet {

struct GameResult {
    int frames{};
    bool screenshot_ok{true};
};

/* 统一帧循环：每帧开启 BeginDrawing、读取输入、计算步长、调用回调、按需截图、EndDrawing。
 * 回调签名为 bool(const Input &, const Clock &, float delta)，返回 true 结束游戏。
 * 退出条件：窗口关闭、退出组合键（Start+Select/guide）、回调返回 true 或达到 frames 上限。
 * 回调内使用 Gfx 时需自行 gfx.begin()/gfx.end()。 */
class GameLoop {
public:
    GameLoop(const RunOptions &options, Display &display);

    template <typename Frame>
    GameResult run(Frame &&frame)
    {
        clock_.reset();
        GameResult result{};
        bool quit = false;
        while (!quit) {
            display_.begin_frame();
            const float delta = run_delta(options_, clock_);
            input_.poll(clock_.elapsed());
            const bool game_quit = frame(input_.input(), clock_, delta);
            const bool last_frame = options_.frames > 0 && result.frames + 1 >= options_.frames;
            if (last_frame && options_.screenshot != nullptr) {
                result.screenshot_ok = display_.screenshot(options_.screenshot);
                if (!result.screenshot_ok) {
                    std::fprintf(stderr, "gizlet: screenshot failed: %s\n", options_.screenshot);
                }
            }
            display_.end_frame();
            ++result.frames;
            quit = display_.should_close() ||
                   action_pressed(input_.input(), Action::Quit) || game_quit || last_frame;
        }
        return result;
    }

private:
    RunOptions options_;
    Display &display_;
    Clock clock_;
    InputDevice input_;
};

} // namespace gizlet
