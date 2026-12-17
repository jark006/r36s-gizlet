#include "gizlet/env.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

#if defined(__linux__)
#include <unistd.h>
#endif

namespace gizlet {

int env_int(const char *name, int fallback, int minimum, int maximum)
{
    const auto *value = env_string(name);
    if (value == nullptr) {
        return fallback;
    }
    std::string_view text{value};
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
        text.remove_prefix(1);
    }
    if (text.starts_with('+')) {
        text.remove_prefix(1);
        if (text.starts_with('-')) {
            return fallback;
        }
    }
    int parsed{};
    const auto *begin = text.data();
    const auto *end = begin + text.size();
    const auto result = std::from_chars(begin, end, parsed);
    return result.ec == std::errc{} && result.ptr == end && parsed >= minimum && parsed <= maximum
        ? parsed : fallback;
}

bool env_flag(const char *name)
{
    const auto *value = env_string(name);
    return value != nullptr && std::string_view{value} != "0";
}

const char *env_string(const char *name)
{
    const auto *value = name != nullptr ? std::getenv(name) : nullptr;
    return value != nullptr && *value != '\0' ? value : nullptr;
}

std::string language()
{
    const auto *value = env_string("GIZLET_LANG");
    if (value == nullptr) {
        return "zh";
    }
    std::string text{value};
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return text.starts_with("en") ? "en" : "zh";
}

bool prefer_chinese()
{
    return language() == "zh";
}

std::string app_dir()
{
    const auto *dir = env_string("GIZLET_APP_DIR");
    return dir != nullptr ? std::string{dir} : std::string{"."};
}

bool file_exists(const std::string &path)
{
    if (path.empty()) {
        return false;
    }
    std::error_code error;
    return std::filesystem::is_regular_file(path, error);
}

namespace {

std::string executable_dir()
{
#if defined(__linux__)
    char buffer[4096];
    const ssize_t size = ::readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (size > 0) {
        buffer[size] = '\0';
        const std::filesystem::path path{buffer};
        return path.parent_path().string();
    }
#endif
    return {};
}

} // namespace

std::string asset_path(std::string_view relative)
{
    const std::filesystem::path requested{std::string{relative}};
    if (relative.empty() || requested.is_absolute()) {
        return requested.string();
    }
    const std::string base = app_dir();
    const std::array<std::string, 4> roots{
        base,
        std::string{"."},
        executable_dir(),
        executable_dir().empty() ? std::string{} : (std::filesystem::path{executable_dir()} / "..").lexically_normal().string(),
    };
    for (const auto &root : roots) {
        if (root.empty()) {
            continue;
        }
        const auto candidate = (std::filesystem::path{root} / requested).string();
        if (file_exists(candidate)) {
            return candidate;
        }
    }
    return (std::filesystem::path{base} / requested).string();
}

} // namespace gizlet
