#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace remote_ops {

inline constexpr std::string_view kDefaultListen = "0.0.0.0:8022";
inline constexpr int kDefaultPort = 8022;
inline constexpr int kMinPort = 1024;
inline constexpr int kMaxPort = 65535;
inline constexpr std::size_t kListenMax = 64;
inline constexpr std::size_t kPskMax = 256;

struct Config {
    std::string listen = std::string{kDefaultListen};
    std::string psk;

    [[nodiscard]] static Config defaults();
    [[nodiscard]] static bool valid_port(int port) noexcept;
    [[nodiscard]] static std::expected<Config, std::string> parse(std::string_view text);
    [[nodiscard]] static std::expected<Config, std::string> load_file(const std::filesystem::path &path);

    [[nodiscard]] std::expected<void, std::string> validate() const;
    [[nodiscard]] std::expected<void, std::string> save_file(const std::filesystem::path &path) const;
    [[nodiscard]] std::optional<std::uint16_t> port() const noexcept;
    [[nodiscard]] int port_or_default() const noexcept;
    void set_port(int port);
};

} // namespace remote_ops
