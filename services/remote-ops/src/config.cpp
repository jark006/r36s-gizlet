#include "config.hpp"

#include "file_descriptor.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cstring>
#include <fcntl.h>
#include <format>
#include <system_error>
#include <unistd.h>

namespace remote_ops {
namespace {

struct ListenAddress {
    std::string_view host;
    std::uint16_t port = 0;
};

[[nodiscard]] std::string_view trim_right(std::string_view value) noexcept
{
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '\r')) {
        value.remove_suffix(1);
    }
    return value;
}

[[nodiscard]] std::string_view trim_left(std::string_view value) noexcept
{
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) {
        value.remove_prefix(1);
    }
    return value;
}

[[nodiscard]] bool valid_ipv4(std::string_view address) noexcept
{
    std::size_t octets = 0;
    std::size_t start = 0;
    while (start <= address.size()) {
        if (octets >= 4) {
            return false;
        }
        const std::size_t dot = address.find('.', start);
        const std::size_t end = dot == std::string_view::npos ? address.size() : dot;
        const std::string_view part = address.substr(start, end - start);
        if (part.empty() || part.size() > 3) {
            return false;
        }
        int value = 0;
        const auto result = std::from_chars(part.data(), part.data() + part.size(), value);
        if (result.ec != std::errc{} || result.ptr != part.data() + part.size() || value > 255) {
            return false;
        }
        ++octets;
        if (dot == std::string_view::npos) {
            break;
        }
        start = dot + 1;
        if (start == address.size()) {
            return false;
        }
    }
    return octets == 4;
}

[[nodiscard]] std::optional<ListenAddress> parse_listen(std::string_view listen) noexcept
{
    const std::size_t colon = listen.rfind(':');
    if (colon == std::string_view::npos || colon == 0 || colon >= kListenMax) {
        return std::nullopt;
    }
    const std::string_view host = listen.substr(0, colon);
    if (!valid_ipv4(host)) {
        return std::nullopt;
    }
    const std::string_view digits = listen.substr(colon + 1);
    if (digits.empty() || digits.size() > 5) {
        return std::nullopt;
    }
    int port = 0;
    const auto result = std::from_chars(digits.data(), digits.data() + digits.size(), port);
    if (result.ec != std::errc{} || result.ptr != digits.data() + digits.size() || !Config::valid_port(port)) {
        return std::nullopt;
    }
    return ListenAddress{host, static_cast<std::uint16_t>(port)};
}

[[nodiscard]] bool valid_psk(std::string_view psk) noexcept
{
    if (psk.size() >= kPskMax) {
        return false;
    }
    return std::ranges::all_of(psk, [](char value) {
        const auto byte = static_cast<unsigned char>(value);
        return byte >= 0x20 && byte != 0x7f;
    });
}

[[nodiscard]] std::string error_with_errno(std::string_view action, const std::filesystem::path &path, int error)
{
    return std::format("{} {}: {}", action, path.string(), std::strerror(error));
}

} // namespace

Config Config::defaults()
{
    return Config{};
}

bool Config::valid_port(int port) noexcept
{
    return port >= kMinPort && port <= kMaxPort;
}

std::expected<Config, std::string> Config::parse(std::string_view text)
{
    Config parsed;
    std::size_t offset = 0;
    while (offset < text.size()) {
        const std::size_t newline = text.find('\n', offset);
        const std::size_t end = newline == std::string_view::npos ? text.size() : newline;
        std::string_view line = text.substr(offset, end - offset);
        if (line.size() >= 512) {
            return std::unexpected("configuration line is too long");
        }
        line = trim_right(line);
        line = trim_left(line);
        if (!line.empty() && line.front() != '#') {
            const std::size_t equals = line.find('=');
            if (equals == std::string_view::npos) {
                return std::unexpected("configuration line has no '='");
            }
            const std::string_view raw_key = line.substr(0, equals);
            if (raw_key.empty() || raw_key.size() >= 32) {
                return std::unexpected("invalid configuration key");
            }
            const std::string_view key = trim_right(raw_key);
            const std::string_view value = trim_left(line.substr(equals + 1));
            if (key == "listen") {
                if (value.size() >= kListenMax) {
                    return std::unexpected("listen address is too long");
                }
                parsed.listen = std::string{value};
            } else if (key == "psk") {
                if (value.size() >= kPskMax) {
                    return std::unexpected("PSK is too long");
                }
                parsed.psk = std::string{value};
            } else {
                return std::unexpected(std::format("unknown configuration key: {}", key));
            }
        }
        if (newline == std::string_view::npos) {
            break;
        }
        offset = newline + 1;
    }

    if (auto valid = parsed.validate(); !valid) {
        return std::unexpected(valid.error());
    }
    return parsed;
}

std::expected<Config, std::string> Config::load_file(const std::filesystem::path &path)
{
    FileDescriptor file{::open(path.c_str(), O_RDONLY | O_CLOEXEC)};
    if (!file) {
        const int error = errno;
        if (error == ENOENT) {
            return Config::defaults();
        }
        return std::unexpected(error_with_errno("cannot open", path, error));
    }

    std::string text;
    std::array<char, 4096> buffer{};
    while (true) {
        const ssize_t count = ::read(file.get(), buffer.data(), buffer.size());
        if (count < 0) {
            const int error = errno;
            if (error == EINTR) {
                continue;
            }
            return std::unexpected(error_with_errno("cannot read", path, error));
        }
        if (count == 0) {
            break;
        }
        const auto size = static_cast<std::size_t>(count);
        if (text.size() + size > 4096) {
            return std::unexpected("configuration file is too large");
        }
        text.append(buffer.data(), size);
    }
    return Config::parse(text);
}

std::expected<void, std::string> Config::validate() const
{
    if (!parse_listen(listen)) {
        return std::unexpected("invalid listen address: expected IPv4:port with port 1024-65535");
    }
    if (!valid_psk(psk)) {
        return std::unexpected("invalid PSK: must be under 256 printable bytes");
    }
    return {};
}

std::expected<void, std::string> Config::save_file(const std::filesystem::path &path) const
{
    if (auto valid = validate(); !valid) {
        return std::unexpected(valid.error());
    }

    std::filesystem::path temporary = path;
    temporary += ".tmp";
    FileDescriptor file{::open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600)};
    if (!file) {
        return std::unexpected(error_with_errno("cannot write", temporary, errno));
    }

    const std::string text = std::format("listen={}\npsk={}\n", listen, psk);
    std::size_t written = 0;
    while (written < text.size()) {
        const ssize_t count = ::write(file.get(), text.data() + written, text.size() - written);
        if (count < 0) {
            const int error = errno;
            if (error == EINTR) {
                continue;
            }
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return std::unexpected(error_with_errno("cannot write", temporary, error));
        }
        if (count == 0) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return std::unexpected(std::format("cannot write {}: short write", temporary.string()));
        }
        written += static_cast<std::size_t>(count);
    }
    if (::fsync(file.get()) != 0) {
        const int error = errno;
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return std::unexpected(error_with_errno("cannot sync", temporary, error));
    }
    if (::close(file.release()) != 0) {
        const int error = errno;
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return std::unexpected(error_with_errno("cannot close", temporary, error));
    }
    if (::rename(temporary.c_str(), path.c_str()) != 0) {
        const int error = errno;
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return std::unexpected(error_with_errno("cannot replace", path, error));
    }
    return {};
}

std::optional<std::uint16_t> Config::port() const noexcept
{
    const auto parsed = parse_listen(listen);
    if (!parsed) {
        return std::nullopt;
    }
    return parsed->port;
}

int Config::port_or_default() const noexcept
{
    const auto value = port();
    return value ? static_cast<int>(*value) : kDefaultPort;
}

void Config::set_port(int port)
{
    if (const auto parsed = parse_listen(listen)) {
        listen = std::format("{}:{}", parsed->host, port);
        return;
    }
    listen = std::format("0.0.0.0:{}", port);
}

} // namespace remote_ops
