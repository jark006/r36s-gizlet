#include "gizlet/clock.hpp"

#include "gizlet/env.hpp"

#include <algorithm>
#include <chrono>
#include <charconv>
#include <cstdio>
#include <string_view>

namespace gizlet {

namespace {

double steady_now()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

} // namespace

Clock::Clock()
{
    reset();
}

void Clock::reset()
{
    reset(steady_now());
}

void Clock::reset(double now_seconds)
{
    start_ = now_seconds;
    last_ = now_seconds;
    elapsed_ = 0.0;
    smoothed_ms_ = 16.0;
}

double Clock::tick()
{
    return tick_at(steady_now());
}

double Clock::tick_at(double now_seconds)
{
    double delta = now_seconds - last_;
    if (!(delta > 0.0)) {
        delta = 0.0;
    }
    last_ = now_seconds;
    elapsed_ = std::max(0.0, now_seconds - start_);
    const double clamped = std::min(delta, 0.25);
    smoothed_ms_ = std::max(smoothed_ms_ * 0.9 + clamped * 1000.0 * 0.1, 0.1);
    return clamped;
}

namespace {

bool parse_size(const char *text, int &width, int &height)
{
    if (text == nullptr) {
        return false;
    }
    const std::string_view value{text};
    const auto separator = value.find('x');
    if (separator == std::string_view::npos || separator == 0 || separator + 1 >= value.size()) {
        return false;
    }
    const auto parse = [](std::string_view part, int &out) {
        int number{};
        const auto result = std::from_chars(part.data(), part.data() + part.size(), number);
        if (result.ec != std::errc{} || result.ptr != part.data() + part.size() || number < 160 ||
            number > 8192) {
            return false;
        }
        out = number;
        return true;
    };
    return parse(value.substr(0, separator), width) &&
           parse(value.substr(separator + 1), height);
}

} // namespace

RunOptions run_options()
{
    RunOptions options{};
    options.frames = env_int("GIZLET_SDK_FRAMES", 0, 0, 600000);
    options.fixed_delta_ms = env_int("GIZLET_SDK_FIXED_DELTA_MS", 0, 0, 250);
    options.autoplay = env_flag("GIZLET_SDK_AUTOPLAY");
    const char *audio = env_string("GIZLET_SDK_AUDIO");
    options.audio = audio == nullptr || std::string_view{audio} != "0";
    options.screenshot = env_string("GIZLET_SDK_SCREENSHOT");
    options.debug_state = env_string("GIZLET_SDK_DEBUG_STATE");
    parse_size(env_string("GIZLET_SDK_WINDOW"), options.window_width, options.window_height);
    options.persist_saves =
        options.frames == 0 && !options.autoplay && options.debug_state == nullptr;
    return options;
}

float run_delta(const RunOptions &options, Clock &clock)
{
    const float elapsed = static_cast<float>(clock.tick());
    return options.fixed_delta_ms > 0 ? static_cast<float>(options.fixed_delta_ms) / 1000.0f
                                      : elapsed;
}

} // namespace gizlet
