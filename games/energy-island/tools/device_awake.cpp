// 诊断期间临时请求唤醒；超时或退出即释放，不修改系统设置。
#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>
#include <unistd.h>
#include <time.h>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
volatile std::sig_atomic_t stopped{};
void stop(int)
{
    stopped = 1;
}
long monotonic_seconds()
{
    timespec now{};
    ::clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec;
}
} // namespace

int main(int argc, char **argv)
{
    char *end = nullptr;
    const long seconds = argc == 2 ? std::strtol(argv[1], &end, 10) : 0;
    if (argc != 2 || !end || *end != '\0' || seconds < 1 || seconds > 1800)
    {
        std::fprintf(stderr, "用法：device-awake 1～1800秒\n");
        return 2;
    }
    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    const char *override_path = std::getenv("ENERGY_ISLAND_POWER_SOCKET");
    const char *socket_path = override_path ? override_path : "/run/gizlet/power.sock";
    if (std::strlen(socket_path) >= sizeof(address.sun_path))
    {
        ::close(fd);
        return 2;
    }
    std::snprintf(address.sun_path, sizeof(address.sun_path), "%s", socket_path);
    if (fd < 0 || ::connect(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0)
    {
        std::perror("power socket");
        if (fd >= 0)
        {
            ::close(fd);
        }
        return 1;
    }
    std::signal(SIGTERM, stop);
    std::signal(SIGINT, stop);
    std::signal(SIGPIPE, SIG_IGN);
    constexpr char request[] = "awake\nscreen on\n";
    if (::write(fd, request, sizeof(request) - 1) != sizeof(request) - 1)
    {
        ::close(fd);
        return 1;
    }
    std::puts("Temporary awake request sent; connection held until exit or timeout.");
    std::fflush(stdout);
    const long deadline = monotonic_seconds() + seconds;
    while (!stopped && monotonic_seconds() < deadline)
    {
        pollfd event{fd, POLLIN, 0};
        const int result = ::poll(&event, 1, 500);
        if (result < 0 && errno != EINTR)
        {
            break;
        }
        if (event.revents & (POLLHUP | POLLERR | POLLNVAL))
        {
            break;
        }
        if (event.revents & POLLIN)
        {
            char message[256]{};
            const auto size = ::read(fd, message, sizeof(message) - 1);
            if (size <= 0 || std::strstr(message, "battery-low"))
            {
                break;
            }
        }
    }
    constexpr char release[] = "release\n";
    const auto released = ::write(fd, release, sizeof(release) - 1);
    ::close(fd);
    std::puts("Temporary awake connection closed.");
    return released == sizeof(release) - 1 ? 0 : 1;
}
