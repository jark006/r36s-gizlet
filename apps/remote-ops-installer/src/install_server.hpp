#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace remote_ops_installer {

enum class Phase {
    Idle,
    Receiving,
    WaitingConfirmation,
};

struct LogEntry {
    bool ok = false;
    std::string summary;
};

struct Snapshot {
    Phase phase = Phase::Idle;
    std::string detail;
    std::vector<LogEntry> history;
};

class InstallerState {
public:
    void set_phase(Phase phase, std::string detail = {});
    void add_log(bool ok, std::string summary);
    [[nodiscard]] Snapshot snapshot() const;

private:
    mutable std::mutex mutex_;
    Snapshot snapshot_;
};

struct ServerOptions {
    std::uint16_t port = 18023;
    std::filesystem::path home_dir = "/home";
    std::string gizlet_bin = "gizlet";
};

class InstallerServer {
public:
    InstallerServer(ServerOptions options, std::shared_ptr<InstallerState> state);
    ~InstallerServer();
    InstallerServer(const InstallerServer &) = delete;
    InstallerServer &operator=(const InstallerServer &) = delete;

    bool start(std::string &error);
    void stop();
    [[nodiscard]] std::uint16_t port() const noexcept;

private:
    void run();
    void handle_client(int fd);
    void cleanup_staging() const;

    ServerOptions options_;
    std::shared_ptr<InstallerState> state_;
    int listen_fd_ = -1;
    std::uint16_t port_ = 0;
    std::atomic<bool> stop_requested_{false};
    std::thread thread_;
    std::atomic<std::uint64_t> sequence_{0};
};

} // namespace remote_ops_installer
