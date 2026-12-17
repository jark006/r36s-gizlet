#include "script.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <print>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>

namespace remote_ops {
namespace {

[[nodiscard]] std::string_view trim_spaces(std::string_view value) noexcept
{
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) {
        value.remove_suffix(1);
    }
    return value;
}

[[nodiscard]] int parse_wait_frames(std::string_view value) noexcept
{
    int frames = 0;
    const auto result = std::from_chars(value.data(), value.data() + value.size(), frames);
    return result.ec == std::errc{} ? frames : 0;
}

} // namespace

std::vector<ScriptStep> parse_script(std::string_view text)
{
    std::vector<ScriptStep> steps;
    std::size_t offset = 0;
    while (offset < text.size()) {
        const std::size_t delimiter = text.find_first_of(",;\n", offset);
        const std::size_t end = delimiter == std::string_view::npos ? text.size() : delimiter;
        const std::string_view token = trim_spaces(text.substr(offset, end - offset));
        if (!token.empty()) {
            if (token.starts_with("wait:")) {
                steps.emplace_back(WaitAction{parse_wait_frames(token.substr(5))});
            } else if (token.starts_with("shot:")) {
                steps.emplace_back(ScreenshotAction{std::filesystem::path{token.substr(5)}});
            } else if (token == "up") {
                steps.emplace_back(KeyAction{Key::Up});
            } else if (token == "down") {
                steps.emplace_back(KeyAction{Key::Down});
            } else if (token == "left") {
                steps.emplace_back(KeyAction{Key::Left});
            } else if (token == "right") {
                steps.emplace_back(KeyAction{Key::Right});
            } else if (token == "a") {
                steps.emplace_back(KeyAction{Key::A});
            } else if (token == "b") {
                steps.emplace_back(KeyAction{Key::B});
            } else if (token == "quit") {
                steps.emplace_back(QuitAction{});
            } else {
                std::println(stderr, "remote-ops-settings: ignoring script token '{}'", token);
            }
        }
        if (delimiter == std::string_view::npos) {
            break;
        }
        offset = delimiter + 1;
    }
    return steps;
}

ScriptRunner::ScriptRunner(std::vector<ScriptStep> steps) : steps_(std::move(steps))
{
}

bool ScriptRunner::empty() const noexcept
{
    return steps_.empty();
}

std::optional<Key> ScriptRunner::next_key()
{
    if (index_ >= steps_.size() || wait_frames_ > 0) {
        if (wait_frames_ > 0) {
            --wait_frames_;
        }
        return std::nullopt;
    }

    const ScriptStep &step = steps_[index_++];
    return std::visit(
        [this](const auto &action) -> std::optional<Key> {
            using Action = std::decay_t<decltype(action)>;
            if constexpr (std::is_same_v<Action, WaitAction>) {
                wait_frames_ = std::max(0, action.frames);
                return std::nullopt;
            } else if constexpr (std::is_same_v<Action, KeyAction>) {
                return action.key;
            } else if constexpr (std::is_same_v<Action, ScreenshotAction>) {
                pending_screenshot_ = action.path;
                return std::nullopt;
            } else {
                quit_requested_ = true;
                return std::nullopt;
            }
        },
        step);
}

std::optional<std::filesystem::path> ScriptRunner::take_screenshot()
{
    return std::exchange(pending_screenshot_, std::nullopt);
}

bool ScriptRunner::quit_requested() const noexcept
{
    return quit_requested_;
}

} // namespace remote_ops
