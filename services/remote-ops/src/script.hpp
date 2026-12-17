#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

namespace remote_ops {

enum class Key {
    Up,
    Down,
    Left,
    Right,
    A,
    B,
};

struct WaitAction {
    int frames = 0;
};

struct KeyAction {
    Key key = Key::A;
};

struct ScreenshotAction {
    std::filesystem::path path;
};

struct QuitAction {
};

using ScriptStep = std::variant<WaitAction, KeyAction, ScreenshotAction, QuitAction>;

[[nodiscard]] std::vector<ScriptStep> parse_script(std::string_view text);

class ScriptRunner {
public:
    ScriptRunner() = default;
    explicit ScriptRunner(std::vector<ScriptStep> steps);

    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] std::optional<Key> next_key();
    [[nodiscard]] std::optional<std::filesystem::path> take_screenshot();
    [[nodiscard]] bool quit_requested() const noexcept;

private:
    std::vector<ScriptStep> steps_;
    std::size_t index_ = 0;
    int wait_frames_ = 0;
    std::optional<std::filesystem::path> pending_screenshot_;
    bool quit_requested_ = false;
};

} // namespace remote_ops
