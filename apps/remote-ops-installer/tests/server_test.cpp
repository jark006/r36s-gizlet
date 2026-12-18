#include "install_protocol.hpp"
#include "install_server.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <netinet/in.h>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void check(bool condition, std::string_view expression, int line)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL %s:%d: %.*s\n", __FILE__, line, static_cast<int>(expression.size()),
                     expression.data());
        ++failures;
    }
}

#define CHECK(expression) check(static_cast<bool>(expression), #expression, __LINE__)

struct Response {
    int status = 0;
    std::string body;
};

bool send_all(int fd, std::string_view data)
{
    while (!data.empty()) {
        const ssize_t written = ::send(fd, data.data(), data.size(), MSG_NOSIGNAL);
        if (written <= 0) {
            if (written < 0 && errno == EINTR) {
                continue;
            }
            return false;
        }
        data.remove_prefix(static_cast<std::size_t>(written));
    }
    return true;
}

Response raw_request(std::uint16_t port, std::string_view raw)
{
    const int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return {};
    }
    timeval timeout{};
    timeout.tv_sec = 5;
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(fd, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) != 0) {
        ::close(fd);
        return {};
    }
    const bool sent = send_all(fd, raw);
    ::shutdown(fd, SHUT_WR);
    std::string reply;
    if (sent) {
        char buffer[4096];
        for (;;) {
            const ssize_t count = ::recv(fd, buffer, sizeof(buffer), 0);
            if (count > 0) {
                reply.append(buffer, static_cast<std::size_t>(count));
                continue;
            }
            if (count < 0 && errno == EINTR) {
                continue;
            }
            break;
        }
    }
    ::close(fd);

    Response response;
    if (!reply.starts_with("HTTP/1.1 ")) {
        return response;
    }
    const std::size_t first_space = reply.find(' ', 9);
    if (first_space == std::string::npos) {
        return response;
    }
    response.status = std::atoi(reply.substr(9, first_space - 9).c_str());
    const std::size_t separator = reply.find("\r\n\r\n");
    if (separator != std::string::npos) {
        response.body = reply.substr(separator + 4);
    }
    return response;
}

Response request(std::uint16_t port, std::string_view method, std::string_view target,
                 std::string_view body = {})
{
    std::string raw = std::string{method} + " " + std::string{target} +
                      " HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: " +
                      std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + std::string{body};
    return raw_request(port, raw);
}

std::string read_file(const std::filesystem::path &path)
{
    std::ifstream file{path};
    if (!file) {
        return {};
    }
    std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return text;
}

bool staging_empty(const std::filesystem::path &home)
{
    std::error_code error;
    const auto dir = home / "remote-ops-installer";
    if (!std::filesystem::is_directory(dir, error)) {
        return false;
    }
    return std::filesystem::is_empty(dir, error);
}

} // namespace

int main()
{
    char pattern[] = "/tmp/remote-ops-installer-test-XXXXXX";
    const char *temp_text = ::mkdtemp(pattern);
    if (temp_text == nullptr) {
        std::fprintf(stderr, "server test: mkdtemp failed\n");
        return 1;
    }
    const std::filesystem::path temp{temp_text};
    const std::filesystem::path home = temp / "home";
    std::filesystem::create_directories(home);

    const std::filesystem::path log_path = temp / "log.txt";
    const std::filesystem::path fail_flag = temp / "fail";
    const std::filesystem::path script = temp / "fake-gizlet";
    {
        std::ofstream out{script};
        out << "#!/bin/sh\n"
            << "printf '%s\\n' \"$*\" >> '" << log_path.string() << "'\n"
            << "if [ \"$1\" = host ] && [ \"$2\" = pkg ] && [ \"$3\" = install ]; then\n"
            << "  if [ ! -f '" << home.string() << "'/\"$4\" ]; then\n"
            << "    echo \"missing staged file $4\" >&2\n"
            << "    exit 9\n"
            << "  fi\n"
            << "  cat '" << home.string() << "'/\"$4\" >> '" << log_path.string() << "'\n"
            << "  printf '\\n' >> '" << log_path.string() << "'\n"
            << "fi\n"
            << "if [ -e '" << fail_flag.string() << "' ]; then\n"
            << "  echo 'forced failure' >&2\n"
            << "  exit 3\n"
            << "fi\n"
            << "if [ \"$1\" = store ]; then\n"
            << "  echo 'Game is in the Store queue'\n"
            << "  exit 0\n"
            << "fi\n"
            << "echo '{\"id\":\"io.example.test\",\"version\":\"1.0.0\"}'\n";
    }
    ::chmod(script.c_str(), 0755);

    auto state = std::make_shared<remote_ops_installer::InstallerState>();
    remote_ops_installer::ServerOptions options;
    options.port = 0;
    options.home_dir = home;
    options.gizlet_bin = script.string();
    remote_ops_installer::InstallerServer server{options, state};
    std::string error;
    CHECK(server.start(error));
    if (!error.empty()) {
        std::fprintf(stderr, "server test: start failed: %s\n", error.c_str());
    }
    const std::uint16_t port = server.port();
    CHECK(port != 0);

    Response status = request(port, "GET", "/status");
    CHECK(status.status == 200);
    CHECK(status.body.find("\"phase\":\"idle\"") != std::string::npos);

    Response install = request(port, "PUT", "/install/game.gzl", "package-bytes");
    CHECK(install.status == 200);
    CHECK(install.body.find("\"ok\":true") != std::string::npos);
    CHECK(install.body.find("io.example.test") != std::string::npos);
    CHECK(staging_empty(home));
    const std::string log_after_install = read_file(log_path);
    CHECK(log_after_install.find("host pkg install remote-ops-installer/upload-") != std::string::npos);
    CHECK(log_after_install.find("package-bytes") != std::string::npos);

    Response bad_name = request(port, "PUT", "/install/notes.txt", "hello");
    CHECK(bad_name.status == 400);

    {
        std::ofstream flag{fail_flag};
        flag << "fail\n";
    }
    Response failed = request(port, "PUT", "/install/fail.gzl", "broken-package");
    CHECK(failed.status == 500);
    CHECK(failed.body.find("\"ok\":false") != std::string::npos);
    CHECK(failed.body.find("forced failure") != std::string::npos);
    CHECK(staging_empty(home));
    std::filesystem::remove(fail_flag);

    Response store = request(port, "POST", "/store-install?dev=1", "gizlet.io/gizlet/rocket");
    CHECK(store.status == 200);
    CHECK(store.body.find("\"ok\":true") != std::string::npos);
    CHECK(store.body.find("Store queue") != std::string::npos);
    const std::string log_after_store = read_file(log_path);
    CHECK(log_after_store.find("store install gizlet.io/gizlet/rocket --dev") != std::string::npos);

    Response empty_link = request(port, "POST", "/store-install", "   ");
    CHECK(empty_link.status == 400);

    Response chunked =
        raw_request(port, "POST /store-install HTTP/1.1\r\nHost: 127.0.0.1\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n");
    CHECK(chunked.status == 400);

    Response too_large = raw_request(
        port, "PUT /install/big.gzl HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 999999999999\r\n\r\n");
    CHECK(too_large.status == 413);

    Response unknown = request(port, "GET", "/missing");
    CHECK(unknown.status == 404);

    Response after = request(port, "GET", "/status");
    CHECK(after.status == 200);
    CHECK(after.body.find("\"phase\":\"idle\"") != std::string::npos);
    CHECK(after.body.find("history") != std::string::npos);

    server.stop();
    std::error_code ignored;
    std::filesystem::remove_all(temp, ignored);

    if (failures != 0) {
        std::fprintf(stderr, "server test: %d failure(s)\n", failures);
        return 1;
    }
    std::printf("install-server test ok\n");
    return 0;
}
