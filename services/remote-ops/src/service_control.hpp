#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace remote_ops {

struct ServiceStatus {
    bool running = false;
    std::optional<int> pid;
};

class ServiceControl {
public:
    explicit ServiceControl(std::string service_id);

    [[nodiscard]] ServiceStatus status(int fallback_port) const;
    [[nodiscard]] std::expected<void, std::string> perform(std::string_view verb) const;

private:
    static bool parse_net_tcp(const std::filesystem::path &path, int port);
    static bool port_listening(int port);

    std::string service_id_;
};

} // namespace remote_ops
