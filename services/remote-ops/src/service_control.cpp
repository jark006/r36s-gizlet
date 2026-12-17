#include "service_control.hpp"

#include <array>
#include <charconv>
#include <cstdio>
#include <format>
#include <fstream>
#include <sstream>
#include <sys/wait.h>
#include <system_error>
#include <utility>

namespace remote_ops {
namespace {

struct CommandResult {
    int exit_code = -1;
    std::string output;
};

class PipeStream {
public:
    explicit PipeStream(FILE *file) noexcept : file_(file)
    {
    }

    ~PipeStream()
    {
        if (file_ != nullptr) {
            ::pclose(file_);
        }
    }

    PipeStream(const PipeStream &) = delete;
    PipeStream &operator=(const PipeStream &) = delete;

    [[nodiscard]] FILE *get() const noexcept
    {
        return file_;
    }

    [[nodiscard]] explicit operator bool() const noexcept
    {
        return file_ != nullptr;
    }

    int close() noexcept
    {
        FILE *file = std::exchange(file_, nullptr);
        return file != nullptr ? ::pclose(file) : -1;
    }

private:
    FILE *file_ = nullptr;
};

std::optional<CommandResult> run_command(const std::string &command)
{
    PipeStream pipe{::popen(command.c_str(), "r")};
    if (!pipe) {
        return std::nullopt;
    }

    std::string output;
    std::array<char, 256> chunk{};
    while (std::fgets(chunk.data(), static_cast<int>(chunk.size()), pipe.get()) != nullptr) {
        output += chunk.data();
    }
    const int status = pipe.close();
    if (status == -1) {
        return std::nullopt;
    }
    const int exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    return CommandResult{exit_code, std::move(output)};
}

std::string trim_command_output(std::string output)
{
    const std::size_t first = output.find_first_not_of("\n ");
    if (first == std::string::npos) {
        return {};
    }
    output.erase(0, first);
    while (!output.empty() && (output.back() == '\n' || output.back() == '\r')) {
        output.pop_back();
    }
    return output;
}

} // namespace

ServiceControl::ServiceControl(std::string service_id) : service_id_(std::move(service_id))
{
}

bool ServiceControl::parse_net_tcp(const std::filesystem::path &path, int port)
{
    std::ifstream file{path};
    if (!file) {
        return false;
    }
    std::string line;
    if (!std::getline(file, line)) {
        return false;
    }
    while (std::getline(file, line)) {
        std::istringstream fields{line};
        std::string slot;
        std::string local;
        std::string remote;
        std::string state_text;
        if (!(fields >> slot >> local >> remote >> state_text)) {
            continue;
        }
        unsigned int state = 0;
        const auto state_result = std::from_chars(state_text.data(), state_text.data() + state_text.size(), state, 16);
        if (state_result.ec != std::errc{} || state_result.ptr != state_text.data() + state_text.size() || state != 0x0A) {
            continue;
        }
        const std::size_t colon = local.rfind(':');
        if (colon == std::string::npos) {
            continue;
        }
        const char *begin = local.data() + colon + 1;
        const char *end = local.data() + local.size();
        unsigned int listening_port = 0;
        const auto port_result = std::from_chars(begin, end, listening_port, 16);
        if (port_result.ec == std::errc{} && port_result.ptr == end && listening_port == static_cast<unsigned int>(port)) {
            return true;
        }
    }
    return false;
}

bool ServiceControl::port_listening(int port)
{
    return parse_net_tcp("/proc/net/tcp", port) || parse_net_tcp("/proc/net/tcp6", port);
}

ServiceStatus ServiceControl::status(int fallback_port) const
{
    ServiceStatus result;
    const std::string command = std::format("LC_ALL=C gizlet service status {} 2>&1", service_id_);
    const auto command_result = run_command(command);
    bool known = false;
    if (command_result && command_result->exit_code == 0) {
        const std::string &output = command_result->output;
        const std::size_t state_position = output.find("state: ");
        if (state_position != std::string::npos) {
            known = true;
            const std::string_view state{output.data() + state_position + 7, output.size() - state_position - 7};
            result.running = state.starts_with("running") || state.starts_with("active") ||
                             state.starts_with("starting") || state.starts_with("restarting");
            const std::size_t pid_position = state.find("(pid ");
            if (pid_position != std::string_view::npos) {
                const char *begin = state.data() + pid_position + 5;
                const char *end = state.data() + state.size();
                int pid = 0;
                const auto pid_result = std::from_chars(begin, end, pid);
                if (pid_result.ec == std::errc{} && pid_result.ptr != begin) {
                    result.pid = pid;
                }
            }
        }
    }
    if (!known && fallback_port > 0) {
        result.running = port_listening(fallback_port);
    }
    return result;
}

std::expected<void, std::string> ServiceControl::perform(std::string_view verb) const
{
    const std::string command = std::format("LC_ALL=C gizlet service {} {} 2>&1", verb, service_id_);
    const auto command_result = run_command(command);
    if (!command_result || command_result->exit_code != 0) {
        return std::unexpected(command_result ? trim_command_output(command_result->output) : std::string{});
    }
    return {};
}

} // namespace remote_ops
