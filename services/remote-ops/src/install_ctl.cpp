// remote-ops-install: 通过本机回环接口把 .gzl 包或商店链接交给
// RemoteOps 安装器 App（io.github.jark006.remote-ops-installer）。
#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <format>
#include <netinet/in.h>
#include <optional>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

constexpr std::uint16_t kDefaultPort = 18023;

struct Options {
    std::uint16_t port = kDefaultPort;
    enum class Mode {
        None,
        InstallFile,
        StoreInstall,
        Status,
    } mode = Mode::None;
    std::string value;
    bool dev = false;
    bool help = false;
};

[[nodiscard]] std::optional<std::string_view> environment(std::string_view name)
{
    const std::string key{name};
    if (const char *value = std::getenv(key.c_str()); value != nullptr && *value != '\0') {
        return std::string_view{value};
    }
    return std::nullopt;
}

[[nodiscard]] bool parse_port(std::string_view text, std::uint16_t &port) noexcept
{
    unsigned value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size() || value > 65535U) {
        return false;
    }
    port = static_cast<std::uint16_t>(value);
    return true;
}

void usage(const char *program)
{
    std::fprintf(stderr,
                 "usage: %s [--port N] FILE.gzl\n"
                 "       %s [--port N] --store LINK [--dev]\n"
                 "       %s [--port N] --status\n"
                 "  env REMOTE_OPS_INSTALLER_PORT  installer app port on 127.0.0.1 (default %u)\n",
                 program, program, program, static_cast<unsigned>(kDefaultPort));
}

[[nodiscard]] std::string sanitize_filename(std::string_view raw)
{
    std::string name;
    for (const char character : raw) {
        const auto byte = static_cast<unsigned char>(character);
        if ((byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'z') ||
            (byte >= 'A' && byte <= 'Z') || character == '.' || character == '_' || character == '-') {
            name.push_back(character);
        } else {
            name.push_back('_');
        }
    }
    while (!name.empty() && name.front() == '.') {
        name.erase(name.begin());
    }
    if (name.empty() || name == ".gzl") {
        name = "package.gzl";
    }
    std::string lowered = name;
    for (char &character : lowered) {
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character - 'A' + 'a');
        }
    }
    if (!lowered.ends_with(".gzl") || name.size() <= 4) {
        name = "package.gzl";
    }
    return name;
}

[[nodiscard]] bool has_gzl_extension(std::string_view filename)
{
    if (filename.size() < 4) {
        return false;
    }
    std::string tail{filename.substr(filename.size() - 4)};
    for (char &character : tail) {
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character - 'A' + 'a');
        }
    }
    return tail == ".gzl";
}

[[nodiscard]] int connect_loopback(std::uint16_t port, std::string &error)
{
    const int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        error = std::format("cannot create socket: {}", std::strerror(errno));
        return -1;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(fd, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) != 0) {
        error = std::format("cannot reach RemoteOps Installer at 127.0.0.1:{}: {}", port, std::strerror(errno));
        ::close(fd);
        return -1;
    }
    timeval timeout{};
    timeout.tv_sec = 60;
    ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    return fd;
}

[[nodiscard]] bool send_all(int fd, std::string_view data)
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

[[nodiscard]] bool receive_response(int fd, int &status, std::string &body, std::string &error)
{
    std::string raw;
    char buffer[4096];
    for (;;) {
        const ssize_t count = ::recv(fd, buffer, sizeof(buffer), 0);
        if (count > 0) {
            raw.append(buffer, static_cast<std::size_t>(count));
            continue;
        }
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count < 0) {
            error = std::format("cannot read the installer's answer: {}", std::strerror(errno));
            return false;
        }
        break;
    }
    if (!raw.starts_with("HTTP/1.1 ")) {
        error = "the installer sent an invalid HTTP answer";
        return false;
    }
    const std::size_t first_space = raw.find(' ', 9);
    if (first_space == std::string::npos) {
        error = "the installer sent an invalid HTTP status";
        return false;
    }
    const std::string status_text = raw.substr(9, first_space - 9);
    int parsed_status = 0;
    const auto result = std::from_chars(status_text.data(), status_text.data() + status_text.size(), parsed_status);
    if (result.ec != std::errc{}) {
        error = "the installer sent an invalid HTTP status";
        return false;
    }
    status = parsed_status;
    const std::size_t separator = raw.find("\r\n\r\n");
    body = separator == std::string::npos ? std::string{} : raw.substr(separator + 4);
    return true;
}

[[nodiscard]] int finish_response(int fd, std::string &error)
{
    int status = 0;
    std::string body;
    const bool ok = receive_response(fd, status, body, error);
    ::close(fd);
    if (!ok) {
        return 1;
    }
    if (body.empty()) {
        body = "(empty response)";
    }
    std::printf("%s\n", body.c_str());
    return status >= 200 && status < 300 ? 0 : 1;
}

[[nodiscard]] bool send_small_request(int fd, std::string_view request, std::string &error)
{
    if (!send_all(fd, request)) {
        error = std::format("cannot send the request: {}", std::strerror(errno));
        return false;
    }
    return true;
}

[[nodiscard]] Options parse_options(int argc, char **argv)
{
    Options options;
    if (const auto env = environment("REMOTE_OPS_INSTALLER_PORT")) {
        std::uint16_t port = 0;
        if (parse_port(*env, port)) {
            options.port = port;
        }
    }
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument{argv[index]};
        if (argument == "--help" || argument == "-h") {
            options.help = true;
        } else if (argument == "--dev") {
            options.dev = true;
        } else if (argument == "--store") {
            if (index + 1 >= argc) {
                options.mode = Options::Mode::None;
                options.help = true;
                break;
            }
            options.mode = Options::Mode::StoreInstall;
            options.value = argv[++index];
        } else if (argument == "--status") {
            options.mode = Options::Mode::Status;
        } else if (argument == "--port") {
            if (index + 1 >= argc || !parse_port(argv[++index], options.port)) {
                std::fprintf(stderr, "remote-ops-install: invalid --port value\n");
                options.mode = Options::Mode::None;
                options.help = true;
                break;
            }
        } else if (argument.starts_with('-')) {
            std::fprintf(stderr, "remote-ops-install: unknown option %.*s\n",
                         static_cast<int>(argument.size()), argument.data());
            options.help = true;
            break;
        } else if (options.mode == Options::Mode::None) {
            options.mode = Options::Mode::InstallFile;
            options.value = argv[index];
        } else {
            std::fprintf(stderr, "remote-ops-install: only one file may be installed at a time\n");
            options.help = true;
            break;
        }
    }
    return options;
}

} // namespace

int main(int argc, char **argv)
{
    const Options options = parse_options(argc, argv);
    if (options.help || options.mode == Options::Mode::None) {
        usage(argv[0]);
        return options.help ? 0 : 2;
    }

    std::string error;
    if (options.mode == Options::Mode::Status) {
        const int fd = connect_loopback(options.port, error);
        if (fd < 0) {
            std::fprintf(stderr, "remote-ops-install: %s; open the RemoteOps Installer app on the handheld first\n",
                         error.c_str());
            return 1;
        }
        if (!send_small_request(fd, std::format("GET /status HTTP/1.1\r\nHost: 127.0.0.1:{}\r\nConnection: close\r\n\r\n",
                                                options.port),
                                error)) {
            ::close(fd);
            std::fprintf(stderr, "remote-ops-install: %s\n", error.c_str());
            return 1;
        }
        const int result = finish_response(fd, error);
        if (!error.empty()) {
            std::fprintf(stderr, "remote-ops-install: %s\n", error.c_str());
        }
        return result;
    }

    if (options.mode == Options::Mode::StoreInstall) {
        if (options.value.empty()) {
            std::fprintf(stderr, "remote-ops-install: the Store link is empty\n");
            return 2;
        }
        const std::string target = options.dev ? "/store-install?dev=1" : "/store-install";
        const std::string body_text = options.value;
        const int fd = connect_loopback(options.port, error);
        if (fd < 0) {
            std::fprintf(stderr, "remote-ops-install: %s; open the RemoteOps Installer app on the handheld first\n",
                         error.c_str());
            return 1;
        }
        const std::string request =
            std::format("POST {} HTTP/1.1\r\nHost: 127.0.0.1:{}\r\nContent-Type: text/plain\r\n"
                        "Content-Length: {}\r\nConnection: close\r\n\r\n{}",
                        target, options.port, body_text.size(), body_text);
        if (!send_small_request(fd, request, error)) {
            ::close(fd);
            std::fprintf(stderr, "remote-ops-install: %s\n", error.c_str());
            return 1;
        }
        const int result = finish_response(fd, error);
        if (!error.empty()) {
            std::fprintf(stderr, "remote-ops-install: %s\n", error.c_str());
        }
        return result;
    }

    const std::filesystem::path path{options.value};
    if (!has_gzl_extension(path.filename().string())) {
        std::fprintf(stderr, "remote-ops-install: %s is not a .gzl package\n", options.value.c_str());
        return 2;
    }
    const int file_fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (file_fd < 0) {
        std::fprintf(stderr, "remote-ops-install: cannot open %s: %s\n", options.value.c_str(), std::strerror(errno));
        return 2;
    }
    struct stat info {};
    if (::fstat(file_fd, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size <= 0) {
        ::close(file_fd);
        std::fprintf(stderr, "remote-ops-install: %s is not a non-empty regular file\n", options.value.c_str());
        return 2;
    }
    const auto size = static_cast<std::uint64_t>(info.st_size);
    if (size > 2ULL * 1024ULL * 1024ULL * 1024ULL) {
        ::close(file_fd);
        std::fprintf(stderr, "remote-ops-install: %s is larger than 2 GiB\n", options.value.c_str());
        return 2;
    }

    const int fd = connect_loopback(options.port, error);
    if (fd < 0) {
        ::close(file_fd);
        std::fprintf(stderr, "remote-ops-install: %s; open the RemoteOps Installer app on the handheld first\n",
                     error.c_str());
        return 1;
    }
    const std::string name = sanitize_filename(path.filename().string());
    const std::string header =
        std::format("PUT /install/{} HTTP/1.1\r\nHost: 127.0.0.1:{}\r\nContent-Type: application/octet-stream\r\n"
                    "Content-Length: {}\r\nConnection: close\r\n\r\n",
                    name, options.port, size);
    if (!send_small_request(fd, header, error)) {
        ::close(fd);
        ::close(file_fd);
        std::fprintf(stderr, "remote-ops-install: %s\n", error.c_str());
        return 1;
    }
    std::uint64_t sent = 0;
    char buffer[64 * 1024];
    while (sent < size) {
        const std::size_t want = static_cast<std::size_t>(std::min<std::uint64_t>(size - sent, sizeof(buffer)));
        const ssize_t count = ::read(file_fd, buffer, want);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            error = std::format("cannot read {}: {}", options.value, std::strerror(errno));
            break;
        }
        if (count == 0) {
            error = std::format("{} changed while it was being sent", options.value);
            break;
        }
        if (!send_all(fd, std::string_view{buffer, static_cast<std::size_t>(count)})) {
            error = std::format("cannot send the package: {}", std::strerror(errno));
            break;
        }
        sent += static_cast<std::uint64_t>(count);
    }
    ::close(file_fd);
    if (!error.empty()) {
        ::close(fd);
        std::fprintf(stderr, "remote-ops-install: %s\n", error.c_str());
        return 1;
    }
    const int result = finish_response(fd, error);
    if (!error.empty()) {
        std::fprintf(stderr, "remote-ops-install: %s\n", error.c_str());
    }
    return result;
}
