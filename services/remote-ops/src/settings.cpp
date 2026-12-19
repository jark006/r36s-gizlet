#include "config.hpp"
#include "evdev.hpp"
#include "raylib.h"
#include "script.hpp"
#include "service_control.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#ifndef RO_VERSION
#define RO_VERSION "dev"
#endif

namespace remote_ops {
namespace {

constexpr std::string_view kVersion = RO_VERSION;
constexpr std::string_view kDefaultServiceId = "io.github.jark006.remote-ops";

constexpr Color kBackground{13, 17, 23, 255};
constexpr Color kPanel{22, 27, 34, 255};
constexpr Color kBorder{48, 54, 61, 255};
constexpr Color kText{230, 237, 243, 255};
constexpr Color kDim{139, 148, 158, 255};
constexpr Color kAccent{31, 111, 235, 255};
constexpr Color kGreen{63, 185, 80, 255};
constexpr Color kRed{248, 81, 73, 255};
constexpr Color kWhite{255, 255, 255, 255};
constexpr Color kLink{88, 166, 255, 255};

constexpr float kDesignHeight = 480.0f;
constexpr float kTitleFontSize = 32.0f;
constexpr float kBodyFontSize = 26.0f;
constexpr float kSmallFontSize = 18.0f;
constexpr float kGuideBodyFontSize = 24.0f;
constexpr float kHeadingFontSize = 26.0f;

[[nodiscard]] float screen_scale() noexcept
{
    return std::clamp(static_cast<float>(GetScreenHeight()) / kDesignHeight, 0.75f, 3.0f);
}

[[nodiscard]] float pixel_size(float base_size, float scale) noexcept
{
    return std::max(1.0f, std::round(base_size * scale));
}

enum class TextId : std::size_t {
    Title,
    Subtitle,
    Status,
    Running,
    Stopped,
    Unknown,
    StartService,
    StopService,
    RestartService,
    Port,
    Psk,
    PskDefault,
    PskCustom,
    Guide,
    Exit,
    HintMain,
    HintGuide,
    GuideTitle,
    GuideStep1,
    GuideUrl,
    GuideStep2,
    GuideIpHint,
    GuideRemoteHint,
    GuideStep3,
    GuideStep4,
    HintEdit,
    EditPort,
    EditPsk,
    PskHint,
    PortHint,
    Del,
    Clear,
    Cancel,
    Ok,
    Saved,
    SavedRestart,
    Started,
    StoppedMessage,
    Restarted,
    ErrorCommand,
    ErrorPort,
    ErrorTooLong,
    Count,
};

struct LocalizedText {
    std::string_view en;
    std::string_view zh;
};

constexpr std::array<LocalizedText, std::to_underlying(TextId::Count)> kTexts{{
    {"RemoteOps Agent", "RemoteOps 代理"},
    {"Background service settings", "后台服务设置"},
    {"Service status", "服务状态"},
    {"Running", "运行中"},
    {"Stopped", "已停止"},
    {"Unknown", "未知"},
    {"Start service", "启动服务"},
    {"Stop service", "停止服务"},
    {"Restart service", "重启服务"},
    {"Listen port", "监听端口"},
    {"Connection key", "连接密钥"},
    {"Default (built-in)", "默认（内置）"},
    {"Custom", "自定义"},
    {"Setup guide", "使用说明"},
    {"Exit settings", "退出设置"},
    {"D-pad Select  A Confirm  B Back", "方向键 选择  A 确认  B 返回"},
    {"B Back", "B 返回"},
    {"Connect RemoteOps MCP", "连接 RemoteOps MCP"},
    {"1. Download RemoteOps Proxy for your computer:", "1. 在电脑上下载对应系统的 RemoteOps Proxy："},
    {"https://github.com/jark006/RemoteOps", "https://github.com/jark006/RemoteOps"},
    {"2. In your AI client, add a stdio MCP server:", "2. 在 AI 客户端添加 stdio MCP 服务："},
    {"(replace <device-ip> with the handheld IP; client starts proxy)", "（将 <device-ip> 替换为掌机 IP；客户端会自动启动 proxy）"},
    {"(optional: omit --remote; AI can call set_remote with the IP/port)", "（--remote 可选；省略后让 AI 调用 set_remote 设置 IP/端口）"},
    {"3. Custom key: AI calls set_remote with matching \"psk\".", "3. 自定义密钥：由 AI 调用 set_remote 传入相同 \"psk\"。"},
    {"4. Reload MCP; AI can then control this handheld.", "4. 保存并重新加载 MCP 服务，AI 即可操作掌机。"},
    {"D-pad Move  A Enter  B Cancel", "方向键 移动  A 输入  B 取消"},
    {"Edit listen port", "编辑监听端口"},
    {"Edit connection key", "编辑连接密钥"},
    {"Leave empty to use the built-in key", "留空则使用内置默认密钥"},
    {"Port range 1024-65535", "端口范围 1024-65535"},
    {"DEL", "删除"},
    {"Clear", "清空"},
    {"Cancel", "取消"},
    {"OK", "确定"},
    {"Saved; applies on next start", "已保存，下次启动生效"},
    {"Saved and restarted service", "已保存并重启服务"},
    {"Service started", "服务已启动"},
    {"Service stopped", "服务已停止"},
    {"Service restarted", "服务已重启"},
    {"Action failed", "操作失败"},
    {"Invalid port (1024-65535)", "端口无效（1024-65535）"},
    {"Input too long", "输入过长"},
}};

constexpr std::array<std::string_view, 4> kPskRows{
    "abcdefghij",
    "klmnopqrst",
    "uvwxyz0123",
    "456789-_.",
};

constexpr std::array<std::string_view, 1> kPortRows{
    "0123456789",
};

constexpr std::string_view translated(bool chinese, TextId id) noexcept
{
    const LocalizedText &entry = kTexts[std::to_underlying(id)];
    return chinese ? entry.zh : entry.en;
}

enum class Mode {
    Main = 0,
    Keyboard = 1,
    Guide = 2,
};

enum class KeyboardMode {
    Port,
    Psk,
};

enum class ToastKind {
    None,
    Ok,
    Error,
};

struct AppOptions {
    bool self_test = false;
    std::optional<std::string> script;
    std::optional<std::filesystem::path> screenshot;
    std::optional<std::string> state_dir;
    std::optional<std::string> lang;
    std::optional<std::string> swap_ab;
};

[[nodiscard]] std::optional<std::string_view> environment(std::string_view name)
{
    const std::string key{name};
    const char *value = std::getenv(key.c_str());
    if (value == nullptr) {
        return std::nullopt;
    }
    return std::string_view{value};
}

[[nodiscard]] bool is_chinese(std::string_view language) noexcept
{
    return language.size() >= 2 && std::tolower(static_cast<unsigned char>(language[0])) == 'z' &&
           std::tolower(static_cast<unsigned char>(language[1])) == 'h';
}

[[nodiscard]] bool valid_service_id(std::string_view service_id) noexcept
{
    if (service_id.empty()) {
        return false;
    }
    return std::ranges::all_of(service_id, [](char value) {
        const auto byte = static_cast<unsigned char>(value);
        return std::isalnum(byte) != 0 || byte == '.' || byte == '-' || byte == '_';
    });
}

[[nodiscard]] AppOptions parse_options(std::span<char *> arguments)
{
    AppOptions options;
    for (std::size_t index = 1; index < arguments.size(); ++index) {
        const std::string_view argument{arguments[index]};
        const auto next_value = [&]() -> std::optional<std::string_view> {
            if (index + 1 >= arguments.size()) {
                return std::nullopt;
            }
            return std::string_view{arguments[++index]};
        };
        if (argument == "--self-test") {
            options.self_test = true;
        } else if (argument == "--script") {
            if (const auto value = next_value()) {
                options.script = std::string{*value};
            }
        } else if (argument == "--screenshot") {
            if (const auto value = next_value()) {
                options.screenshot = std::filesystem::path{*value};
            }
        } else if (argument == "--state-dir") {
            if (const auto value = next_value()) {
                options.state_dir = std::string{*value};
            }
        } else if (argument == "--lang") {
            if (const auto value = next_value()) {
                options.lang = std::string{*value};
            }
        } else if (argument == "--swap-ab") {
            if (const auto value = next_value()) {
                options.swap_ab = std::string{*value};
            }
        }
    }
    return options;
}

[[nodiscard]] std::filesystem::path resolve_config_path(const AppOptions &options)
{
    std::string state_dir;
    if (options.state_dir && !options.state_dir->empty()) {
        state_dir = *options.state_dir;
    } else if (const auto value = environment("GIZLET_STATE_DIR"); value && !value->empty()) {
        state_dir = std::string{*value};
    } else if (const auto value = environment("HOME"); value && !value->empty()) {
        state_dir = std::string{*value};
    } else {
        state_dir = ".";
    }
    return std::filesystem::path{state_dir} / "config";
}

[[nodiscard]] bool resolve_chinese(const AppOptions &options)
{
    if (options.lang) {
        return is_chinese(*options.lang);
    }
    const auto value = environment("GIZLET_LANG");
    return value && is_chinese(*value);
}

[[nodiscard]] bool resolve_swap_ab(const AppOptions &options)
{
    if (options.swap_ab) {
        return *options.swap_ab == "1";
    }
    const auto value = environment("GIZLET_SWAP_AB");
    return value && *value == "1";
}

[[nodiscard]] std::string resolve_service_id()
{
    const auto value = environment("GIZLET_SERVICE_ID");
    if (value && valid_service_id(*value)) {
        return std::string{*value};
    }
    return std::string{kDefaultServiceId};
}

struct PreparedScript {
    ScriptRunner runner;
    bool from_file = false;
};

[[nodiscard]] PreparedScript prepare_script(const AppOptions &options, const std::filesystem::path &config_path)
{
    std::optional<std::string> script_text = options.script;
    if (!script_text) {
        if (const auto value = environment("REMOTE_OPS_SETTINGS_SCRIPT")) {
            script_text = std::string{*value};
        }
    }
    if (options.screenshot && !script_text) {
        const std::string generated = std::format("wait:8,shot:{},quit", options.screenshot->string());
        return PreparedScript{ScriptRunner{parse_script(generated)}, false};
    }
    if (script_text) {
        return PreparedScript{ScriptRunner{parse_script(*script_text)}, false};
    }

    const std::filesystem::path script_path = config_path.parent_path() / "settings-test-script";
    std::ifstream file{script_path};
    if (!file) {
        return {};
    }
    std::array<char, 1024> buffer{};
    file.read(buffer.data(), static_cast<std::streamsize>(buffer.size() - 1));
    const auto count = file.gcount();
    std::string text(buffer.data(), static_cast<std::size_t>(count));
    file.close();
    std::error_code ignored;
    std::filesystem::remove(script_path, ignored);
    auto steps = parse_script(text);
    const bool used = !steps.empty();
    return PreparedScript{ScriptRunner{std::move(steps)}, used};
}

void append_utf8_codepoints(std::string_view text, std::vector<int> &codepoints)
{
    for (std::size_t index = 0; index < text.size();) {
        const auto lead = static_cast<unsigned char>(text[index]);
        int codepoint = 0;
        std::size_t extra = 0;
        if (lead < 0x80) {
            codepoint = lead;
        } else if ((lead & 0xE0) == 0xC0) {
            codepoint = lead & 0x1F;
            extra = 1;
        } else if ((lead & 0xF0) == 0xE0) {
            codepoint = lead & 0x0F;
            extra = 2;
        } else if ((lead & 0xF8) == 0xF0) {
            codepoint = lead & 0x07;
            extra = 3;
        } else {
            ++index;
            continue;
        }
        if (index + extra >= text.size()) {
            break;
        }
        bool valid = true;
        for (std::size_t offset = 1; offset <= extra; ++offset) {
            const auto byte = static_cast<unsigned char>(text[index + offset]);
            if ((byte & 0xC0) != 0x80) {
                valid = false;
                break;
            }
            codepoint = (codepoint << 6) | (byte & 0x3F);
        }
        if (valid) {
            codepoints.push_back(codepoint);
        }
        index += extra + 1;
    }
}

[[nodiscard]] std::vector<int> font_codepoints()
{
    std::vector<int> codepoints;
    codepoints.reserve(256);
    for (int value = 32; value < 127; ++value) {
        codepoints.push_back(value);
    }
    codepoints.push_back('?');
    for (const LocalizedText &entry : kTexts) {
        append_utf8_codepoints(entry.en, codepoints);
        append_utf8_codepoints(entry.zh, codepoints);
    }
    std::ranges::sort(codepoints);
    const auto [first, last] = std::ranges::unique(codepoints);
    codepoints.erase(first, last);
    return codepoints;
}

[[nodiscard]] std::vector<unsigned char> read_binary_file(const std::filesystem::path &path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return {};
    }
    const std::streamoff size = static_cast<std::streamoff>(file.tellg());
    if (size <= 0) {
        return {};
    }
    std::vector<unsigned char> data(static_cast<std::size_t>(size));
    file.seekg(0, std::ios::beg);
    if (!file.read(reinterpret_cast<char *>(data.data()), static_cast<std::streamsize>(size))) {
        return {};
    }
    return data;
}

void draw_text(const Font &font, std::string_view text, float x, float y, float size, float spacing, Color color)
{
    DrawTextEx(font, text.data(), Vector2{std::round(x), std::round(y)}, size, spacing, color);
}

[[nodiscard]] float text_width(const Font &font, std::string_view text, float size, float spacing)
{
    return MeasureTextEx(font, text.data(), size, spacing).x;
}

[[nodiscard]] std::size_t utf8_sequence_length(unsigned char lead) noexcept
{
    if (lead < 0x80) {
        return 1;
    }
    if ((lead & 0xE0) == 0xC0) {
        return 2;
    }
    if ((lead & 0xF0) == 0xE0) {
        return 3;
    }
    if ((lead & 0xF8) == 0xF0) {
        return 4;
    }
    return 1;
}

[[nodiscard]] std::vector<std::string> wrap_text(const Font &font, std::string_view text, float max_width,
                                                  float size, float spacing)
{
    std::vector<std::string> lines;
    std::string line;

    const auto append_to_empty_line = [&](const std::string &word) {
        if (text_width(font, word, size, spacing) <= max_width) {
            line = word;
            return;
        }
        for (std::size_t position = 0; position < word.size();) {
            const std::size_t length = std::min(
                utf8_sequence_length(static_cast<unsigned char>(word[position])), word.size() - position);
            std::string candidate = line;
            candidate.append(word, position, length);
            if (!line.empty() && text_width(font, candidate, size, spacing) > max_width) {
                lines.push_back(std::move(line));
                line.assign(word, position, length);
            } else {
                line = std::move(candidate);
            }
            position += length;
        }
    };

    const auto append_word = [&](const std::string &word, bool add_space) {
        if (line.empty()) {
            append_to_empty_line(word);
            return;
        }
        std::string candidate = line;
        if (add_space) {
            candidate.push_back(' ');
        }
        candidate.append(word);
        if (text_width(font, candidate, size, spacing) <= max_width) {
            line = std::move(candidate);
            return;
        }
        lines.push_back(std::move(line));
        line.clear();
        append_to_empty_line(word);
    };

    bool space_pending = false;
    for (std::size_t index = 0; index < text.size();) {
        const auto lead = static_cast<unsigned char>(text[index]);
        if (lead == '\n') {
            if (!line.empty()) {
                lines.push_back(std::move(line));
                line.clear();
            }
            space_pending = false;
            ++index;
            continue;
        }
        if (lead == ' ' || lead == '\t' || lead == '\r') {
            space_pending = true;
            ++index;
            continue;
        }
        std::size_t length = 1;
        if (lead < 0x80) {
            while (index + length < text.size()) {
                const auto next = static_cast<unsigned char>(text[index + length]);
                if (next < 0x21 || next > 0x7E) {
                    break;
                }
                ++length;
            }
        } else {
            length = std::min(utf8_sequence_length(lead), text.size() - index);
        }
        const std::string word{text.substr(index, length)};
        append_word(word, space_pending && !line.empty());
        space_pending = false;
        index += length;
    }
    if (!line.empty()) {
        lines.push_back(std::move(line));
    }
    return lines;
}

float draw_text_wrapped(const Font &font, std::string_view text, float x, float y, float max_width,
                        float size, float spacing, Color color, float line_height)
{
    for (const std::string &line : wrap_text(font, text, max_width, size, spacing)) {
        draw_text(font, line, x, y, size, spacing, color);
        y += line_height;
    }
    return y;
}

void draw_text_centered(const Font &font, std::string_view text, float center_x, float y, float size, float spacing,
                        Color color)
{
    const float width = text_width(font, text, size, spacing);
    draw_text(font, text, center_x - width * 0.5f, y, size, spacing, color);
}

void draw_text_right(const Font &font, std::string_view text, float right, float y, float size, float spacing,
                     Color color)
{
    const float width = text_width(font, text, size, spacing);
    draw_text(font, text, right - width, y, size, spacing, color);
}

void take_screenshot(const std::filesystem::path &path)
{
    Image image = LoadImageFromScreen();
    if (image.data == nullptr) {
        std::println(stderr, "remote-ops-settings: cannot capture the screen");
        return;
    }
    if (!ExportImage(image, path.c_str())) {
        std::println(stderr, "remote-ops-settings: cannot save {}", path.string());
    }
    UnloadImage(image);
}

class SettingsApp {
public:
    explicit SettingsApp(const AppOptions &options);
    int run();

private:
    void set_toast(std::string_view message, ToastKind kind);
    void refresh_status();
    void service_action(std::string_view verb, TextId ok_text);
    void apply_config_change();
    void load_fonts();
    [[nodiscard]] std::optional<Key> poll_input();
    void handle_key(Key key);
    void activate_main();
    void open_keyboard(KeyboardMode mode);
    void keyboard_activate();
    [[nodiscard]] int keyboard_rows(KeyboardMode mode) const noexcept;
    [[nodiscard]] char keyboard_cell(KeyboardMode mode, int row, int col) const;
    void draw_main(float scale) const;
    void draw_guide(float scale) const;
    void draw_keyboard(float scale) const;

    bool chinese_ = false;
    bool swap_ab_ = false;
    std::string service_id_;
    std::filesystem::path config_path_;
    Config config_;
    ServiceControl service_;
    ScriptRunner script_;
    ServiceStatus status_;
    Mode mode_ = Mode::Main;
    KeyboardMode keyboard_mode_ = KeyboardMode::Port;
    int focus_ = 0;
    std::string input_buffer_;
    int keyboard_row_ = 0;
    int keyboard_col_ = 0;
    std::string toast_;
    ToastKind toast_kind_ = ToastKind::None;
    int toast_frames_ = 0;
    Font font_body_{};
    Font font_small_{};
    Font font_guide_body_{};
    Font font_title_{};
    Font font_heading_{};
    bool have_font_ = false;
    GamepadInput gamepad_;
    bool exit_requested_ = false;
    int frames_ = 0;
    bool self_test_ = false;
    bool script_file_used_ = false;
};

SettingsApp::SettingsApp(const AppOptions &options)
    : chinese_(resolve_chinese(options)),
      swap_ab_(resolve_swap_ab(options)),
      service_id_(resolve_service_id()),
      config_path_(resolve_config_path(options)),
      config_(Config::defaults()),
      service_(service_id_)
{
    self_test_ = options.self_test;
    if (auto loaded = Config::load_file(config_path_); loaded) {
        config_ = std::move(*loaded);
    } else {
        set_toast(loaded.error(), ToastKind::Error);
    }

    PreparedScript prepared = prepare_script(options, config_path_);
    script_ = std::move(prepared.runner);
    script_file_used_ = prepared.from_file;
    if (self_test_ && script_.empty()) {
        script_ = ScriptRunner{parse_script("wait:6,quit")};
    }
}

void SettingsApp::set_toast(std::string_view message, ToastKind kind)
{
    toast_.assign(message);
    toast_kind_ = kind;
    toast_frames_ = 120;
}

void SettingsApp::refresh_status()
{
    status_ = service_.status(config_.port_or_default());
}

void SettingsApp::service_action(std::string_view verb, TextId ok_text)
{
    if (const auto result = service_.perform(verb); !result) {
        if (result.error().empty()) {
            set_toast(translated(chinese_, TextId::ErrorCommand), ToastKind::Error);
        } else {
            set_toast(result.error(), ToastKind::Error);
        }
    } else {
        set_toast(translated(chinese_, ok_text), ToastKind::Ok);
    }
    refresh_status();
}

void SettingsApp::apply_config_change()
{
    const bool was_running = status_.running;
    if (const auto saved = config_.save_file(config_path_); !saved) {
        set_toast(saved.error(), ToastKind::Error);
        return;
    }
    if (was_running) {
        service_action("restart", TextId::SavedRestart);
    } else {
        set_toast(translated(chinese_, TextId::Saved), ToastKind::Ok);
        refresh_status();
    }
}

int SettingsApp::keyboard_rows(KeyboardMode mode) const noexcept
{
    return mode == KeyboardMode::Port ? 1 : 4;
}

char SettingsApp::keyboard_cell(KeyboardMode mode, int row, int col) const
{
    if (mode == KeyboardMode::Port) {
        return kPortRows[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)];
    }
    return kPskRows[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)];
}

void SettingsApp::open_keyboard(KeyboardMode mode)
{
    mode_ = Mode::Keyboard;
    keyboard_mode_ = mode;
    keyboard_row_ = 0;
    keyboard_col_ = 0;
    if (mode == KeyboardMode::Port) {
        input_buffer_ = std::to_string(config_.port_or_default());
    } else {
        input_buffer_ = config_.psk;
    }
}

void SettingsApp::keyboard_activate()
{
    const int rows = keyboard_rows(keyboard_mode_);
    if (keyboard_row_ < rows) {
        const char cell = keyboard_cell(keyboard_mode_, keyboard_row_, keyboard_col_);
        const std::size_t limit = keyboard_mode_ == KeyboardMode::Port ? 5 : 127;
        if (input_buffer_.size() >= limit) {
            set_toast(translated(chinese_, TextId::ErrorTooLong), ToastKind::Error);
            return;
        }
        input_buffer_.push_back(cell);
        return;
    }

    switch (keyboard_col_) {
    case 0:
        if (!input_buffer_.empty()) {
            input_buffer_.pop_back();
        }
        break;
    case 1:
        input_buffer_.clear();
        break;
    case 2:
        mode_ = Mode::Main;
        break;
    case 3: {
        if (keyboard_mode_ == KeyboardMode::Port) {
            if (input_buffer_.empty()) {
                set_toast(translated(chinese_, TextId::ErrorPort), ToastKind::Error);
                return;
            }
            const char *begin = input_buffer_.data();
            const char *end = begin + input_buffer_.size();
            int port = 0;
            const auto result = std::from_chars(begin, end, port);
            if (result.ec != std::errc{} || result.ptr != end || !Config::valid_port(port)) {
                set_toast(translated(chinese_, TextId::ErrorPort), ToastKind::Error);
                return;
            }
            config_.set_port(port);
        } else {
            if (input_buffer_.size() >= kPskMax) {
                set_toast(translated(chinese_, TextId::ErrorTooLong), ToastKind::Error);
                return;
            }
            config_.psk = input_buffer_;
        }
        if (const auto valid = config_.validate(); !valid) {
            set_toast(valid.error(), ToastKind::Error);
            return;
        }
        mode_ = Mode::Main;
        apply_config_change();
        break;
    }
    default:
        break;
    }
}

void SettingsApp::activate_main()
{
    switch (focus_) {
    case 0:
        if (status_.running) {
            service_action("stop", TextId::StoppedMessage);
        } else {
            service_action("start", TextId::Started);
        }
        break;
    case 1:
        service_action("restart", TextId::Restarted);
        break;
    case 2:
        open_keyboard(KeyboardMode::Port);
        break;
    case 3:
        open_keyboard(KeyboardMode::Psk);
        break;
    case 4:
        mode_ = Mode::Guide;
        break;
    default:
        exit_requested_ = true;
        break;
    }
}

void SettingsApp::handle_key(Key key)
{
    if (mode_ == Mode::Main) {
        switch (key) {
        case Key::Up:
            focus_ = (focus_ + 5) % 6;
            break;
        case Key::Down:
            focus_ = (focus_ + 1) % 6;
            break;
        case Key::A:
            activate_main();
            break;
        case Key::B:
            exit_requested_ = true;
            break;
        default:
            break;
        }
        return;
    }
    if (mode_ == Mode::Guide) {
        if (key == Key::A || key == Key::B) {
            mode_ = Mode::Main;
        }
        return;
    }

    const int rows = keyboard_rows(keyboard_mode_);
    switch (key) {
    case Key::Up:
        if (keyboard_row_ == rows) {
            keyboard_row_ = rows - 1;
            if (keyboard_col_ > 9) {
                keyboard_col_ = 9;
            }
        } else if (keyboard_row_ > 0) {
            --keyboard_row_;
        }
        break;
    case Key::Down:
        if (keyboard_row_ == rows - 1) {
            keyboard_row_ = rows;
            if (keyboard_col_ > 3) {
                keyboard_col_ = 3;
            }
        } else if (keyboard_row_ < rows - 1) {
            ++keyboard_row_;
        }
        break;
    case Key::Left:
        if (keyboard_col_ > 0) {
            --keyboard_col_;
        }
        break;
    case Key::Right:
        if (keyboard_row_ == rows ? keyboard_col_ < 3 : keyboard_col_ < 9) {
            ++keyboard_col_;
        }
        break;
    case Key::A:
        keyboard_activate();
        break;
    case Key::B:
        mode_ = Mode::Main;
        break;
    }
}

std::optional<Key> SettingsApp::poll_input()
{
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        return Key::Up;
    }
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        return Key::Down;
    }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
        return Key::Left;
    }
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
        return Key::Right;
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE)) {
        return Key::A;
    }
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressed(KEY_ESCAPE)) {
        return Key::B;
    }

    const PadState state = gamepad_.poll();
    if (!state.any()) {
        return std::nullopt;
    }
    if (state.contains(PadButton::Up)) {
        return Key::Up;
    }
    if (state.contains(PadButton::Down)) {
        return Key::Down;
    }
    if (state.contains(PadButton::Left)) {
        return Key::Left;
    }
    if (state.contains(PadButton::Right)) {
        return Key::Right;
    }
    bool physical_a = state.contains(PadButton::East);
    bool physical_b = state.contains(PadButton::South);
    if (swap_ab_) {
        std::swap(physical_a, physical_b);
    }
    if (physical_a) {
        return Key::A;
    }
    if (physical_b) {
        return Key::B;
    }
    return std::nullopt;
}

void SettingsApp::load_fonts()
{
    const std::vector<int> codepoints = font_codepoints();
    std::filesystem::path font_dir;
    if (const auto value = environment("GIZLET_FONT_DIR"); value && !value->empty()) {
        font_dir = *value;
    } else {
        font_dir = "/data/device/runtime/1/share/fonts";
    }
    const std::filesystem::path regular = font_dir / "GizletSans-Regular.ttf";
    const std::filesystem::path bold = font_dir / "GizletSans-Bold.ttf";
    const std::vector<unsigned char> regular_data = read_binary_file(regular);
    if (!regular_data.empty()) {
        const std::vector<unsigned char> bold_data = read_binary_file(bold);
        const std::vector<unsigned char> &title_data = bold_data.empty() ? regular_data : bold_data;
        const float scale = screen_scale();
        const auto load_font = [&](const std::vector<unsigned char> &data, float base_size) {
            return LoadFontFromMemory(".ttf", data.data(), static_cast<int>(data.size()),
                                      static_cast<int>(pixel_size(base_size, scale)), codepoints.data(),
                                      static_cast<int>(codepoints.size()));
        };
        font_body_ = load_font(regular_data, kBodyFontSize);
        font_small_ = load_font(regular_data, kSmallFontSize);
        font_guide_body_ = load_font(regular_data, kGuideBodyFontSize);
        font_title_ = load_font(title_data, kTitleFontSize);
        font_heading_ = load_font(title_data, kHeadingFontSize);
        have_font_ = true;
    } else {
        font_body_ = GetFontDefault();
        font_small_ = GetFontDefault();
        font_guide_body_ = GetFontDefault();
        font_title_ = GetFontDefault();
        font_heading_ = GetFontDefault();
        have_font_ = false;
        chinese_ = false;
    }
}

void SettingsApp::draw_main(float scale) const
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    const float margin = 24.0f * scale;
    const float body = pixel_size(kBodyFontSize, scale);
    const float title = pixel_size(kTitleFontSize, scale);
    const float small = pixel_size(kSmallFontSize, scale);

    ClearBackground(kBackground);
    draw_text(font_title_, translated(chinese_, TextId::Title), margin, 14.0f * scale, title, 1.0f, kText);
    const std::string subtitle = std::format("{}  v{}", translated(chinese_, TextId::Subtitle), kVersion);
    draw_text_right(font_small_, subtitle, static_cast<float>(width) - margin, 22.0f * scale, small, 0.0f, kDim);

    const float panel_y = 62.0f * scale;
    const float panel_h = 68.0f * scale;
    const Rectangle status_rect{margin, panel_y, static_cast<float>(width) - 2.0f * margin, panel_h};
    DrawRectangleRounded(status_rect, 0.18f, 8, kPanel);
    DrawRectangleRoundedLinesEx(status_rect, 0.18f, 8, 1.0f, kBorder);
    draw_text(font_small_, translated(chinese_, TextId::Status), margin + 14.0f * scale, panel_y + 8.0f * scale, small, 0.0f,
              kDim);
    const Color state_color = status_.running ? kGreen : kDim;
    DrawCircle(static_cast<int>(margin + 20.0f * scale), static_cast<int>(panel_y + 42.0f * scale), 6.0f * scale, state_color);
    draw_text(font_body_, translated(chinese_, status_.running ? TextId::Running : TextId::Stopped), margin + 34.0f * scale,
              panel_y + 29.0f * scale, body, 0.0f, state_color);
    if (status_.running && status_.pid && *status_.pid > 0) {
        const std::string pid_text = std::format("PID {}", *status_.pid);
        draw_text_right(font_small_, pid_text, static_cast<float>(width) - margin - 14.0f * scale, panel_y + 30.0f * scale,
                        small, 0.0f, kDim);
    }
    const int port = config_.port_or_default();
    const std::string listen_text = std::format("0.0.0.0:{}", port);
    draw_text_right(font_small_, listen_text, static_cast<float>(width) - margin - 14.0f * scale, panel_y + 8.0f * scale,
                    small, 0.0f, kDim);

    const std::array<std::string_view, 6> labels{
        translated(chinese_, status_.running ? TextId::StopService : TextId::StartService),
        translated(chinese_, TextId::RestartService),
        translated(chinese_, TextId::Port),
        translated(chinese_, TextId::Psk),
        translated(chinese_, TextId::Guide),
        translated(chinese_, TextId::Exit),
    };
    const std::string port_value = std::to_string(port);
    const std::array<std::optional<std::string_view>, 6> values{
        std::nullopt,
        std::nullopt,
        std::string_view{port_value},
        translated(chinese_, config_.psk.empty() ? TextId::PskDefault : TextId::PskCustom),
        std::nullopt,
        std::nullopt,
    };

    float row_y = panel_y + panel_h + 10.0f * scale;
    const float row_h = 42.0f * scale;
    const float row_gap = 4.0f * scale;
    for (std::size_t index = 0; index < labels.size(); ++index) {
        const Rectangle row_rect{margin, row_y, static_cast<float>(width) - 2.0f * margin, row_h};
        const bool selected = focus_ == static_cast<int>(index);
        DrawRectangleRounded(row_rect, 0.2f, 8, selected ? kAccent : kPanel);
        if (!selected) {
            DrawRectangleRoundedLinesEx(row_rect, 0.2f, 8, 1.0f, kBorder);
        }
        draw_text(font_body_, labels[index], margin + 16.0f * scale, row_y + 8.0f * scale, body, 0.0f,
                  selected ? kWhite : kText);
        if (values[index]) {
            draw_text_right(font_small_, *values[index], static_cast<float>(width) - margin - 16.0f * scale,
                            row_y + 11.0f * scale, small, 0.0f, selected ? kWhite : kDim);
        }
        row_y += row_h + row_gap;
    }

    if (toast_frames_ > 0 && !toast_.empty()) {
        const Color color = toast_kind_ == ToastKind::Error ? kRed : kGreen;
        draw_text_centered(font_small_, toast_, static_cast<float>(width) * 0.5f, static_cast<float>(height) - 58.0f * scale,
                           small, 0.0f, color);
    }
    draw_text_centered(font_small_, translated(chinese_, TextId::HintMain), static_cast<float>(width) * 0.5f,
                       static_cast<float>(height) - 30.0f * scale, small, 0.0f, kDim);
}

void SettingsApp::draw_guide(float scale) const
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    const float margin = 24.0f * scale;
    const float small = pixel_size(kSmallFontSize, scale);
    const float body = pixel_size(kGuideBodyFontSize, scale);
    const float title = pixel_size(kTitleFontSize, scale);
    const float heading = pixel_size(kHeadingFontSize, scale);

    ClearBackground(kBackground);
    draw_text(font_title_, translated(chinese_, TextId::Guide), margin, 14.0f * scale, title, 1.0f, kText);
    const std::string version = std::format("v{}", kVersion);
    draw_text_right(font_small_, version, static_cast<float>(width) - margin, 22.0f * scale, small, 0.0f, kDim);

    const Rectangle content{margin, 62.0f * scale, static_cast<float>(width) - 2.0f * margin, 364.0f * scale};
    DrawRectangleRounded(content, 0.05f, 8, kPanel);
    DrawRectangleRoundedLinesEx(content, 0.05f, 8, 1.0f, kBorder);

    const float x = margin + 16.0f * scale;
    const float max_width = content.width - 32.0f * scale;
    float y = 74.0f * scale;
    const float line_h = 29.0f * scale;
    draw_text(font_heading_, translated(chinese_, TextId::GuideTitle), x, y, heading, 1.0f, kText);
    y += 34.0f * scale;
    y = draw_text_wrapped(font_guide_body_, translated(chinese_, TextId::GuideStep1), x, y, max_width, body, 0.0f, kText,
                          line_h)
        + 2.0f * scale;

    const std::string_view url = translated(chinese_, TextId::GuideUrl);
    const float url_width = text_width(font_guide_body_, url, body, 0.0f);
    const Rectangle url_rect{x - 6.0f * scale, y - 4.0f * scale, url_width + 12.0f * scale, 32.0f * scale};
    DrawRectangleRounded(url_rect, 0.2f, 6, kBackground);
    DrawRectangleRoundedLinesEx(url_rect, 0.2f, 6, 1.0f, kBorder);
    draw_text(font_guide_body_, url, x, y, body, 0.0f, kLink);
    y += 40.0f * scale;

    y = draw_text_wrapped(font_guide_body_, translated(chinese_, TextId::GuideStep2), x, y, max_width, body, 0.0f, kText,
                          line_h);
    const std::string command_line = "command: remote-ops-proxy";
    const std::string args_line = std::format("args: [\"--remote\", \"<device-ip>:{}\"]", config_.port_or_default());
    const Rectangle mcp_rect{x - 6.0f * scale, y - 4.0f * scale, max_width + 12.0f * scale, 64.0f * scale};
    DrawRectangleRounded(mcp_rect, 0.12f, 6, kBackground);
    DrawRectangleRoundedLinesEx(mcp_rect, 0.12f, 6, 1.0f, kBorder);
    draw_text(font_guide_body_, command_line, x, y, body, 0.0f, kLink);
    draw_text(font_guide_body_, args_line, x, y + line_h, body, 0.0f, kLink);
    y += 68.0f * scale;
    y = draw_text_wrapped(font_small_, translated(chinese_, TextId::GuideIpHint), x + 12.0f * scale, y,
                          max_width - 12.0f * scale, small, 0.0f, kDim, 24.0f * scale);
    y = draw_text_wrapped(font_small_, translated(chinese_, TextId::GuideRemoteHint), x + 12.0f * scale, y,
                          max_width - 12.0f * scale, small, 0.0f, kDim, 24.0f * scale)
        + 8.0f * scale;

    y = draw_text_wrapped(font_guide_body_, translated(chinese_, TextId::GuideStep3), x, y, max_width, body, 0.0f, kText,
                          line_h)
        + 4.0f * scale;
    draw_text_wrapped(font_guide_body_, translated(chinese_, TextId::GuideStep4), x, y, max_width, body, 0.0f, kText,
                      line_h);

    draw_text_centered(font_small_, translated(chinese_, TextId::HintGuide), static_cast<float>(width) * 0.5f,
                       static_cast<float>(height) - 30.0f * scale, small, 0.0f, kDim);
}

void SettingsApp::draw_keyboard(float scale) const
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    const float margin = 20.0f * scale;
    const float title_size = pixel_size(kTitleFontSize, scale);
    const float body = pixel_size(kBodyFontSize, scale);
    const float small = pixel_size(kSmallFontSize, scale);
    const float grid_width = static_cast<float>(width) - 2.0f * margin;
    const float gap = 4.0f * scale;

    ClearBackground(kBackground);
    draw_text(font_title_, translated(chinese_, keyboard_mode_ == KeyboardMode::Port ? TextId::EditPort : TextId::EditPsk),
              margin, 10.0f * scale, title_size, 1.0f, kText);

    const Rectangle input_rect{margin, 48.0f * scale, grid_width, 50.0f * scale};
    DrawRectangleRounded(input_rect, 0.18f, 8, kPanel);
    DrawRectangleRoundedLinesEx(input_rect, 0.18f, 8, 1.5f, kAccent);
    const std::string shown = std::format("{}_", input_buffer_);
    draw_text(font_body_, shown, margin + 12.0f * scale, 60.0f * scale, body, 0.0f, kText);

    const std::string_view hint = translated(chinese_, keyboard_mode_ == KeyboardMode::Port ? TextId::PortHint : TextId::PskHint);
    draw_text(font_small_, hint, margin, 104.0f * scale, small, 0.0f, kDim);

    const int rows = keyboard_rows(keyboard_mode_);
    const float cell_height = 50.0f * scale;
    const float cell_width = (grid_width - gap * 9.0f) / 10.0f;
    float y = 130.0f * scale;
    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < 10; ++col) {
            const Rectangle cell_rect{margin + static_cast<float>(col) * (cell_width + gap), y, cell_width, cell_height};
            const bool selected = keyboard_row_ == row && keyboard_col_ == col;
            DrawRectangleRounded(cell_rect, 0.2f, 6, selected ? kAccent : kPanel);
            if (!selected) {
                DrawRectangleRoundedLinesEx(cell_rect, 0.2f, 6, 1.0f, kBorder);
            }
            const std::array<char, 2> label{keyboard_cell(keyboard_mode_, row, col), '\0'};
            const float label_width = text_width(font_body_, label.data(), body, 0.0f);
            draw_text(font_body_, label.data(), cell_rect.x + (cell_width - label_width) * 0.5f,
                      y + (cell_height - body) * 0.5f - 1.0f * scale, body, 0.0f, selected ? kWhite : kText);
        }
        y += cell_height + gap;
    }

    y += 6.0f * scale;
    constexpr std::array<TextId, 4> function_ids{TextId::Del, TextId::Clear, TextId::Cancel, TextId::Ok};
    const float function_width = (grid_width - gap * 3.0f) / 4.0f;
    for (int col = 0; col < 4; ++col) {
        const Rectangle function_rect{margin + static_cast<float>(col) * (function_width + gap), y, function_width,
                                      cell_height + 2.0f * scale};
        const bool selected = keyboard_row_ == rows && keyboard_col_ == col;
        DrawRectangleRounded(function_rect, 0.2f, 6, selected ? kAccent : kPanel);
        if (!selected) {
            DrawRectangleRoundedLinesEx(function_rect, 0.2f, 6, 1.0f, kBorder);
        }
        const std::string_view label = translated(chinese_, function_ids[static_cast<std::size_t>(col)]);
        const float label_width = text_width(font_small_, label, small, 0.0f);
        draw_text(font_small_, label, function_rect.x + (function_width - label_width) * 0.5f,
                  y + (cell_height + 2.0f * scale - small) * 0.5f, small, 0.0f, selected ? kWhite : kText);
    }

    if (toast_frames_ > 0 && !toast_.empty()) {
        const Color color = toast_kind_ == ToastKind::Error ? kRed : kGreen;
        draw_text_centered(font_small_, toast_, static_cast<float>(width) * 0.5f, static_cast<float>(height) - 58.0f * scale,
                           small, 0.0f, color);
    }
    draw_text_centered(font_small_, translated(chinese_, TextId::HintEdit), static_cast<float>(width) * 0.5f,
                       static_cast<float>(height) - 30.0f * scale, small, 0.0f, kDim);
}

int SettingsApp::run()
{
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(0, 0, "RemoteOps Agent");
    if (!IsWindowReady()) {
        std::println(stderr, "remote-ops-settings: cannot open a window");
        return 1;
    }
    SetExitKey(KEY_NULL);
    SetTargetFPS(30);
    HideCursor();
    load_fonts();
    gamepad_.rescan();
    refresh_status();

    while (!exit_requested_ && !script_.quit_requested() && !WindowShouldClose()) {
        std::optional<Key> key = poll_input();
        if (const auto script_key = script_.next_key()) {
            key = script_key;
        }
        if (key) {
            handle_key(*key);
        }
        if (frames_ % 60 == 0) {
            refresh_status();
        }
        if (toast_frames_ > 0) {
            --toast_frames_;
        }
        if (gamepad_.empty() && frames_ % 120 == 0) {
            gamepad_.rescan();
        }

        const float scale = screen_scale();
        BeginDrawing();
        if (mode_ == Mode::Main) {
            draw_main(scale);
        } else if (mode_ == Mode::Guide) {
            draw_guide(scale);
        } else {
            draw_keyboard(scale);
        }
        EndDrawing();
        if (const auto screenshot = script_.take_screenshot()) {
            take_screenshot(*screenshot);
        }
        ++frames_;
    }

    if (self_test_) {
        std::println("remote-ops-settings: self-test ok (running={} pid={} font={} port={} zh={})",
                     static_cast<int>(status_.running), status_.pid.value_or(0), static_cast<int>(have_font_),
                     config_.port_or_default(), static_cast<int>(chinese_));
    }
    if (script_file_used_) {
        std::println(stderr,
                     "remote-ops-settings: script finished (frames={} mode={} running={} font={} zh={})",
                     frames_, static_cast<int>(mode_), static_cast<int>(status_.running),
                     static_cast<int>(have_font_), static_cast<int>(chinese_));
        std::fflush(stderr);
    }
    // 不调用 CloseWindow：Runtime 1 的 raylib 6.0 在 DRM 清理阶段会触发 SIGBUS，
    // 直接返回由进程退出释放 DRM master 与描述符。
    return 0;
}

} // namespace
} // namespace remote_ops

int main(int argc, char **argv)
{
    try {
        const std::span<char *> arguments{argv, static_cast<std::size_t>(argc)};
        const remote_ops::AppOptions options = remote_ops::parse_options(arguments);
        remote_ops::SettingsApp app{options};
        return app.run();
    } catch (const std::exception &error) {
        std::println(stderr, "remote-ops-settings: {}", error.what());
        return 1;
    }
}
