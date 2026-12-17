#include "config.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

namespace remote_ops {
namespace {

[[nodiscard]] std::optional<std::string_view> environment(std::string_view name)
{
    const std::string key{name};
    const char *value = std::getenv(key.c_str());
    if (value == nullptr) {
        return std::nullopt;
    }
    return std::string_view{value};
}

[[nodiscard]] std::expected<std::filesystem::path, std::string> package_directory()
{
    std::error_code error;
    const std::filesystem::path executable = std::filesystem::read_symlink("/proc/self/exe", error);
    if (error) {
        return std::unexpected(std::format("cannot locate /proc/self/exe: {}", error.message()));
    }
    const std::filesystem::path root = executable.parent_path().parent_path();
    if (root.empty()) {
        return std::unexpected("cannot locate package directory");
    }
    return root;
}

} // namespace
} // namespace remote_ops

int main()
{
    using namespace remote_ops;

    const auto root = package_directory();
    if (!root) {
        std::println(stderr, "remote-ops-service: {}", root.error());
        return 1;
    }

    const auto state_value = environment("GIZLET_STATE_DIR");
    const std::filesystem::path state_dir =
        state_value && !state_value->empty() ? std::filesystem::path{*state_value} : std::filesystem::path{"."};
    const std::filesystem::path config_path = state_dir / "config";

    Config config = Config::defaults();
    if (auto loaded = Config::load_file(config_path); loaded) {
        config = std::move(*loaded);
    } else {
        std::println(stderr, "remote-ops-service: {}; using defaults", loaded.error());
    }

    const std::filesystem::path agent_path = *root / "bin" / "remote-ops-agent";
    std::vector<std::string> arguments;
    arguments.reserve(config.psk.empty() ? 3 : 5);
    arguments.emplace_back("remote-ops-agent");
    arguments.emplace_back("--listen");
    arguments.push_back(config.listen);
    if (!config.psk.empty()) {
        arguments.emplace_back("--psk");
        arguments.push_back(config.psk);
    }

    std::vector<char *> argv;
    argv.reserve(arguments.size() + 1);
    for (std::string &argument : arguments) {
        argv.push_back(argument.data());
    }
    argv.push_back(nullptr);

    std::println(stderr, "remote-ops-service: starting agent on {} (custom PSK: {})", config.listen,
                 config.psk.empty() ? "no" : "yes");
    ::execv(agent_path.c_str(), argv.data());
    const int error = errno;
    std::println(stderr, "remote-ops-service: cannot execute {}: {}", agent_path.string(), std::strerror(error));
    return 1;
}
