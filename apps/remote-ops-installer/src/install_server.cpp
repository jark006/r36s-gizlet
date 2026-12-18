#include "install_server.hpp"

#include "install_protocol.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <format>
#include <netinet/in.h>
#include <optional>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>

extern char **environ;

namespace remote_ops_installer {
namespace {

constexpr std::size_t kHistoryLimit = 6;

struct CommandResult {
    int exit_code = 127;
    std::string output;
};

[[nodiscard]] bool write_all(int fd, std::string_view data)
{
    while (!data.empty()) {
        const ssize_t written = ::send(fd, data.data(), data.size(), MSG_NOSIGNAL);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (written == 0) {
            return false;
        }
        data.remove_prefix(static_cast<std::size_t>(written));
    }
    return true;
}

[[nodiscard]] bool write_file_all(int fd, std::string_view data)
{
    while (!data.empty()) {
        const ssize_t written = ::write(fd, data.data(), data.size());
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (written == 0) {
            return false;
        }
        data.remove_prefix(static_cast<std::size_t>(written));
    }
    return true;
}

void send_response(int fd, int status, std::string_view reason, std::string_view body)
{
    const std::string response = http_response(status, reason, "application/json; charset=utf-8", body);
    (void)write_all(fd, response);
}

void send_error(int fd, int status, std::string_view reason, std::string_view action,
                std::string_view message)
{
    send_response(fd, status, reason, json_result(false, action, 1, message));
}

[[nodiscard]] CommandResult run_command(const std::string &program, const std::vector<std::string> &arguments)
{
    int pipe_fds[2];
    if (::pipe2(pipe_fds, O_CLOEXEC) != 0) {
        return CommandResult{127, std::format("cannot create pipe: {}", std::strerror(errno))};
    }

    std::vector<char *> argv;
    argv.reserve(arguments.size() + 2);
    argv.push_back(const_cast<char *>(program.c_str()));
    for (const std::string &argument : arguments) {
        argv.push_back(const_cast<char *>(argument.c_str()));
    }
    argv.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, pipe_fds[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions, pipe_fds[1], STDERR_FILENO);
    posix_spawn_file_actions_addclose(&actions, pipe_fds[0]);
    posix_spawn_file_actions_addclose(&actions, pipe_fds[1]);

    pid_t pid = 0;
    const int spawn_error = ::posix_spawnp(&pid, program.c_str(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    ::close(pipe_fds[1]);
    if (spawn_error != 0) {
        ::close(pipe_fds[0]);
        return CommandResult{127, std::format("cannot run {}: {}", program, std::strerror(spawn_error))};
    }

    std::string output;
    char buffer[4096];
    for (;;) {
        const ssize_t count = ::read(pipe_fds[0], buffer, sizeof(buffer));
        if (count > 0) {
            if (output.size() < 256U * 1024U) {
                const std::size_t room = 256U * 1024U - output.size();
                output.append(buffer, std::min(static_cast<std::size_t>(count), room));
            }
            continue;
        }
        if (count < 0 && errno == EINTR) {
            continue;
        }
        break;
    }
    ::close(pipe_fds[0]);

    int status = 0;
    while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    int exit_code = 1;
    if (WIFEXITED(status)) {
        exit_code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        exit_code = 128 + WTERMSIG(status);
    }
    return CommandResult{exit_code, trim(output)};
}

[[nodiscard]] bool create_stage_dir(const std::filesystem::path &path, int &dir_fd, std::string &error)
{
    const std::string text = path.string();
    if (::mkdir(text.c_str(), 0770) != 0 && errno != EEXIST) {
        error = std::format("cannot create {}: {}", text, std::strerror(errno));
        return false;
    }
    dir_fd = ::open(text.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (dir_fd < 0) {
        error = std::format("cannot open {}: {}", text, std::strerror(errno));
        return false;
    }
    return true;
}

[[nodiscard]] bool read_socket(int fd, char *buffer, std::size_t size, std::size_t &got)
{
    for (;;) {
        const ssize_t count = ::recv(fd, buffer, size, 0);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return false;
        }
        got = static_cast<std::size_t>(count);
        return true;
    }
}

[[nodiscard]] bool stream_body_to_file(int fd, std::string_view initial, std::size_t &offset,
                                       std::uint64_t length, int out_fd, std::string &error)
{
    std::uint64_t remaining = length;
    while (remaining > 0) {
        if (offset < initial.size()) {
            const std::size_t count = static_cast<std::size_t>(
                std::min<std::uint64_t>(remaining, initial.size() - offset));
            if (!write_file_all(out_fd, initial.substr(offset, count))) {
                error = std::format("cannot write package: {}", std::strerror(errno));
                return false;
            }
            offset += count;
            remaining -= count;
            continue;
        }
        char buffer[64 * 1024];
        const std::size_t want =
            static_cast<std::size_t>(std::min<std::uint64_t>(remaining, sizeof(buffer)));
        std::size_t got = 0;
        if (!read_socket(fd, buffer, want, got)) {
            error = "the upload ended before Content-Length bytes arrived";
            return false;
        }
        if (!write_file_all(out_fd, std::string_view{buffer, got})) {
            error = std::format("cannot write package: {}", std::strerror(errno));
            return false;
        }
        remaining -= got;
    }
    return true;
}

[[nodiscard]] bool read_small_body(int fd, std::string_view initial, std::size_t &offset,
                                   std::uint64_t length, std::string &body, std::string &error)
{
    body.clear();
    body.reserve(static_cast<std::size_t>(length));
    std::uint64_t remaining = length;
    while (remaining > 0) {
        if (offset < initial.size()) {
            const std::size_t count = static_cast<std::size_t>(
                std::min<std::uint64_t>(remaining, initial.size() - offset));
            body.append(initial.substr(offset, count));
            offset += count;
            remaining -= count;
            continue;
        }
        char buffer[4096];
        const std::size_t want = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, sizeof(buffer)));
        std::size_t got = 0;
        if (!read_socket(fd, buffer, want, got)) {
            error = "the request body ended early";
            return false;
        }
        body.append(buffer, got);
        remaining -= got;
    }
    return true;
}

[[nodiscard]] std::string compact_summary(std::string_view output, bool ok)
{
    std::string first_line;
    for (const char character : output) {
        if (character == '\r' || character == '\n') {
            if (!first_line.empty()) {
                break;
            }
            continue;
        }
        first_line.push_back(character);
    }
    if (first_line.empty()) {
        return ok ? "ok" : "failed";
    }
    if (first_line.size() > 160) {
        first_line.resize(159);
        first_line += "...";
    }
    return first_line;
}

} // namespace

void InstallerState::set_phase(Phase phase, std::string detail)
{
    std::scoped_lock lock{mutex_};
    snapshot_.phase = phase;
    snapshot_.detail = std::move(detail);
}

void InstallerState::add_log(bool ok, std::string summary)
{
    std::scoped_lock lock{mutex_};
    snapshot_.history.push_back(LogEntry{ok, std::move(summary)});
    if (snapshot_.history.size() > kHistoryLimit) {
        snapshot_.history.erase(snapshot_.history.begin(),
                                snapshot_.history.begin() +
                                    static_cast<std::ptrdiff_t>(snapshot_.history.size() - kHistoryLimit));
    }
}

Snapshot InstallerState::snapshot() const
{
    std::scoped_lock lock{mutex_};
    return snapshot_;
}

InstallerServer::InstallerServer(ServerOptions options, std::shared_ptr<InstallerState> state)
    : options_(std::move(options)), state_(std::move(state))
{
}

InstallerServer::~InstallerServer()
{
    stop();
}

std::uint16_t InstallerServer::port() const noexcept
{
    return port_;
}

bool InstallerServer::start(std::string &error)
{
    std::error_code ec;
    std::filesystem::create_directories(options_.home_dir / "remote-ops-installer", ec);
    if (ec) {
        error = std::format("cannot create staging folder under {}: {}", options_.home_dir.string(), ec.message());
        return false;
    }
    cleanup_staging();

    const int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        error = std::format("cannot create socket: {}", std::strerror(errno));
        return false;
    }
    int reuse = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(options_.port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::bind(fd, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) != 0) {
        error = std::format("cannot listen on 127.0.0.1:{}: {}", options_.port, std::strerror(errno));
        ::close(fd);
        return false;
    }
    if (::listen(fd, 8) != 0) {
        error = std::format("cannot listen on 127.0.0.1:{}: {}", options_.port, std::strerror(errno));
        ::close(fd);
        return false;
    }
    socklen_t length = sizeof(address);
    if (::getsockname(fd, reinterpret_cast<sockaddr *>(&address), &length) == 0) {
        port_ = ntohs(address.sin_port);
    } else {
        port_ = options_.port;
    }
    listen_fd_ = fd;
    stop_requested_.store(false);
    thread_ = std::thread([this] { run(); });
    return true;
}

void InstallerServer::stop()
{
    stop_requested_.store(true);
    if (listen_fd_ >= 0) {
        ::shutdown(listen_fd_, SHUT_RDWR);
        ::close(listen_fd_);
        listen_fd_ = -1;
    }
    if (thread_.joinable()) {
        thread_.join();
    }
}

void InstallerServer::cleanup_staging() const
{
    const std::filesystem::path dir = options_.home_dir / "remote-ops-installer";
    struct stat info {};
    if (::lstat(dir.c_str(), &info) != 0 || !S_ISDIR(info.st_mode)) {
        return;
    }
    DIR *handle = ::opendir(dir.c_str());
    if (handle == nullptr) {
        return;
    }
    while (dirent *entry = ::readdir(handle)) {
        const std::string name = entry->d_name;
        if (name.starts_with("upload-") && name.ends_with(".gzl")) {
            std::error_code ignored;
            std::filesystem::remove(dir / name, ignored);
        }
    }
    ::closedir(handle);
}

void InstallerServer::run()
{
    while (!stop_requested_.load()) {
        const int client = ::accept4(listen_fd_, nullptr, nullptr, SOCK_CLOEXEC);
        if (client < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (stop_requested_.load() || errno == EBADF || errno == EINVAL) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        handle_client(client);
        ::close(client);
    }
}

void InstallerServer::handle_client(int fd)
{
    timeval timeout{};
    timeout.tv_sec = 60;
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

    std::string buffer;
    buffer.reserve(4096);
    char chunk[4096];
    std::size_t head_end = std::string::npos;
    while (head_end == std::string::npos) {
        const ssize_t count = ::recv(fd, chunk, sizeof(chunk), 0);
        if (count > 0) {
            buffer.append(chunk, static_cast<std::size_t>(count));
            head_end = buffer.find("\r\n\r\n");
            if (head_end == std::string::npos && buffer.size() > kMaxHeadBytes) {
                send_error(fd, 431, "Request Header Fields Too Large", "http", "request headers are too large");
                return;
            }
            continue;
        }
        if (count < 0 && errno == EINTR) {
            continue;
        }
        return;
    }
    head_end += 4;
    const std::string head_text = buffer.substr(0, head_end);
    const std::string initial = buffer.substr(head_end);
    std::size_t initial_offset = 0;

    const std::optional<RequestHead> parsed = parse_request_head(head_text);
    if (!parsed) {
        send_error(fd, 400, "Bad Request", "http", "malformed HTTP request");
        return;
    }
    if (parsed->chunked) {
        send_error(fd, 400, "Bad Request", "http", "Transfer-Encoding is not supported; send Content-Length");
        return;
    }
    const TargetParts target = split_target(parsed->target);
    const std::string &method = parsed->method;

    if (method == "GET" && target.path == "/") {
        const std::string body =
            "RemoteOps Installer\n"
            "PUT /install/<name>.gzl   upload and install a local .gzl package\n"
            "POST /store-install       body: Store link or GitHub repository\n"
            "GET /status               current state\n";
        (void)write_all(fd, http_response(200, "OK", "text/plain; charset=utf-8", body));
        return;
    }

    if (method == "GET" && target.path == "/status") {
        const Snapshot snapshot = state_->snapshot();
        const char *phase = "idle";
        if (snapshot.phase == Phase::Receiving) {
            phase = "receiving";
        } else if (snapshot.phase == Phase::WaitingConfirmation) {
            phase = "waiting_confirmation";
        }
        std::string history = "[";
        for (std::size_t index = 0; index < snapshot.history.size(); ++index) {
            if (index > 0) {
                history += ",";
            }
            history += std::format("{{\"ok\":{},\"summary\":\"{}\"}}",
                                   snapshot.history[index].ok ? "true" : "false",
                                   json_escape(snapshot.history[index].summary));
        }
        history += "]";
        const std::string body = std::format(
            "{{\"ok\":true,\"app\":\"io.github.jark006.remote-ops-installer\",\"port\":{},\"phase\":\"{}\","
            "\"detail\":\"{}\",\"history\":{}}}",
            port_, phase, json_escape(snapshot.detail), history);
        send_response(fd, 200, "OK", body);
        return;
    }

    if (method == "PUT" && target.path.starts_with("/install/")) {
        const std::string raw_name = percent_decode(target.path.substr(9));
        if (!has_gzl_extension(raw_name)) {
            send_error(fd, 400, "Bad Request", "install-local", "the uploaded file must be a .gzl package");
            return;
        }
        if (!parsed->has_content_length) {
            send_error(fd, 411, "Length Required", "install-local", "Content-Length is required");
            return;
        }
        if (parsed->content_length == 0) {
            send_error(fd, 400, "Bad Request", "install-local", "the package is empty");
            return;
        }
        if (parsed->content_length > kMaxPackageBytes) {
            send_error(fd, 413, "Payload Too Large", "install-local", "the package is larger than 2 GiB");
            return;
        }
        const std::string display_name = sanitize_filename(raw_name);
        const std::filesystem::path stage_dir = options_.home_dir / "remote-ops-installer";
        int dir_fd = -1;
        std::string error;
        if (!create_stage_dir(stage_dir, dir_fd, error)) {
            send_error(fd, 500, "Internal Server Error", "install-local", error);
            return;
        }
        const std::uint64_t sequence = sequence_.fetch_add(1);
        const std::string stored_name = std::format("upload-{}-{}.gzl", static_cast<long>(::getpid()), sequence);
        const int file_fd =
            ::openat(dir_fd, stored_name.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
        if (file_fd < 0) {
            error = std::format("cannot create staging file: {}", std::strerror(errno));
            ::close(dir_fd);
            send_error(fd, 500, "Internal Server Error", "install-local", error);
            return;
        }

        state_->set_phase(Phase::Receiving, display_name);
        const bool received = stream_body_to_file(fd, initial, initial_offset, parsed->content_length, file_fd, error);
        ::close(file_fd);
        if (!received) {
            ::unlinkat(dir_fd, stored_name.c_str(), 0);
            ::close(dir_fd);
            state_->set_phase(Phase::Idle);
            state_->add_log(false, display_name);
            send_error(fd, 400, "Bad Request", "install-local", error);
            return;
        }

        state_->set_phase(Phase::WaitingConfirmation, display_name);
        const std::string relative = std::format("remote-ops-installer/{}", stored_name);
        const CommandResult result =
            run_command(options_.gizlet_bin, {"host", "pkg", "install", relative, "--json"});
        ::unlinkat(dir_fd, stored_name.c_str(), 0);
        ::close(dir_fd);
        state_->set_phase(Phase::Idle);
        const bool ok = result.exit_code == 0;
        std::string message = result.output.empty()
                                  ? (ok ? std::format("installed {}", display_name)
                                        : std::format("gizlet exited with status {}", result.exit_code))
                                  : result.output;
        state_->add_log(ok, std::format("{}: {}", display_name, compact_summary(message, ok)));
        send_response(fd, ok ? 200 : 500, ok ? "OK" : "Internal Server Error",
                      json_result(ok, "install-local", result.exit_code, message));
        return;
    }

    if (method == "POST" && target.path == "/store-install") {
        if (!parsed->has_content_length) {
            send_error(fd, 411, "Length Required", "store-install", "Content-Length is required");
            return;
        }
        if (parsed->content_length > kMaxLinkBytes) {
            send_error(fd, 413, "Payload Too Large", "store-install", "the Store link is too long");
            return;
        }
        std::string error;
        std::string body;
        if (!read_small_body(fd, initial, initial_offset, parsed->content_length, body, error)) {
            send_error(fd, 400, "Bad Request", "store-install", error);
            return;
        }
        const std::string link = trim(body);
        if (link.empty() || link.find_first_of("\r\n\0", 0, 3) != std::string::npos) {
            send_error(fd, 400, "Bad Request", "store-install", "the Store link is empty or malformed");
            return;
        }
        const bool dev = query_flag(target.query, "dev");
        state_->set_phase(Phase::WaitingConfirmation, link);
        std::vector<std::string> args{"store", "install", link};
        if (dev) {
            args.emplace_back("--dev");
        }
        const CommandResult result = run_command(options_.gizlet_bin, args);
        state_->set_phase(Phase::Idle);
        const bool ok = result.exit_code == 0;
        std::string message = result.output.empty()
                                  ? (ok ? std::format("queued {}", link)
                                        : std::format("gizlet exited with status {}", result.exit_code))
                                  : result.output;
        state_->add_log(ok, std::format("{}: {}", link, compact_summary(message, ok)));
        send_response(fd, ok ? 200 : 500, ok ? "OK" : "Internal Server Error",
                      json_result(ok, "store-install", result.exit_code, message));
        return;
    }

    if (method == "GET" || method == "PUT" || method == "POST") {
        send_error(fd, 404, "Not Found", "http", "unknown endpoint");
    } else {
        send_error(fd, 405, "Method Not Allowed", "http", "method not allowed");
    }
}

} // namespace remote_ops_installer
