// 内部真机验证工具：通过内核虚拟手柄发送事件，不冒充实体按键。
#include <linux/uinput.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <glob.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <csignal>
#include <cerrno>
#include <initializer_list>

namespace
{
volatile std::sig_atomic_t stopped{};
void stop(int)
{
    stopped = 1;
}
constexpr const char *kSocket = "/tmp/energy-island-input.sock";
bool game_active()
{
    glob_t files{};
    bool active = false;
    if (::glob("/proc/[0-9]*/cmdline", 0, nullptr, &files) == 0)
    {
        for (std::size_t i = 0; i < files.gl_pathc && !active; ++i)
        {
            FILE *file = std::fopen(files.gl_pathv[i], "r");
            if (!file)
            {
                continue;
            }
            char command[2048]{};
            const auto size = std::fread(command, 1, sizeof(command) - 1, file);
            std::fclose(file);
            for (std::size_t j = 0; j < size; ++j)
            {
                if (command[j] == '\0')
                {
                    command[j] = ' ';
                }
            }
            active = std::strstr(command, "native-io.github.jark006.energy-island-validation-") &&
                     std::strstr(command, "/bin/energy-island");
        }
    }
    ::globfree(&files);
    return active;
}
} // namespace

int main(int argc, char **argv)
{
    if (argc > 2 && std::strcmp(argv[1], "--state") == 0)
    {
        const int fd = ::open(argv[2], O_RDONLY | O_NONBLOCK);
        if (fd < 0)
        {
            return 20;
        }
        unsigned char keys[96]{};
        if (::ioctl(fd, EVIOCGKEY(sizeof(keys)), keys) < 0)
        {
            return 21;
        }
        for (int code : {BTN_DPAD_DOWN, BTN_EAST, BTN_START})
        {
            std::printf("key %d=%d\n", code, (keys[code / 8] >> (code % 8)) & 1);
        }
        int held = 0;
        for (int code = 0; code <= KEY_MAX; ++code)
        {
            if ((keys[code / 8] >> (code % 8)) & 1)
            {
                std::printf("pressed key %d\n", code);
                ++held;
            }
        }
        std::printf("held_keys=%d\n", held);
        unsigned char axes[(ABS_MAX + 8) / 8]{};
        if (::ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(axes)), axes) < 0)
        {
            ::close(fd);
            return 22;
        }
        for (int axis = 0; axis <= ABS_MAX; ++axis)
        {
            if (!((axes[axis / 8] >> (axis % 8)) & 1))
            {
                continue;
            }
            input_absinfo info{};
            if (::ioctl(fd, EVIOCGABS(axis), &info) == 0)
            {
                std::printf("axis %d value=%d min=%d max=%d\n", axis, info.value, info.minimum,
                            info.maximum);
            }
        }
        ::close(fd);
        return 0;
    }
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    std::snprintf(address.sun_path, sizeof(address.sun_path), "%s", kSocket);
    const int sock = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock < 0)
    {
        return 1;
    }
    if (argc > 1)
    {
        if (::connect(sock, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0)
        {
            return 2;
        }
        const auto length = std::strlen(argv[1]);
        if (::write(sock, argv[1], length) != static_cast<ssize_t>(length))
        {
            return 3;
        }
        char response[16]{};
        if (::read(sock, response, sizeof(response) - 1) <= 0)
        {
            return 4;
        }
        std::printf("%s", response);
        ::close(sock);
        return std::strcmp(response, "OK\n") == 0 ? 0 : 12;
    }
    const int fd = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0)
    {
        std::perror("uinput");
        return 5;
    }
    for (int type : {EV_KEY, EV_ABS})
    {
        if (::ioctl(fd, UI_SET_EVBIT, type) != 0)
        {
            return 6;
        }
    }
    constexpr int buttons[]{BTN_SOUTH,     BTN_EAST,      BTN_NORTH,  BTN_WEST,    BTN_TL,
                            BTN_TR,        BTN_TL2,       BTN_TR2,    BTN_SELECT,  BTN_START,
                            BTN_MODE,      BTN_THUMBL,    BTN_THUMBR, BTN_DPAD_UP, BTN_DPAD_DOWN,
                            BTN_DPAD_LEFT, BTN_DPAD_RIGHT};
    for (int code : buttons)
    {
        if (::ioctl(fd, UI_SET_KEYBIT, code) != 0)
        {
            return 7;
        }
    }
    for (int axis : {ABS_X, ABS_Y, ABS_RX, ABS_RY})
    {
        if (::ioctl(fd, UI_SET_ABSBIT, axis) != 0)
        {
            return 8;
        }
        uinput_abs_setup setup{};
        setup.code = static_cast<__u16>(axis);
        setup.absinfo.minimum = -32768;
        setup.absinfo.maximum = 32767;
        if (::ioctl(fd, UI_ABS_SETUP, &setup) != 0)
        {
            return 9;
        }
    }
    uinput_setup setup{};
    setup.id.bustype = BUS_USB;
    setup.id.vendor = 0x1234;
    setup.id.product = 0x3600;
    setup.id.version = 1;
    std::snprintf(setup.name, sizeof(setup.name), "energy-island-qa");
    if (::ioctl(fd, UI_DEV_SETUP, &setup) != 0 || ::ioctl(fd, UI_DEV_CREATE) != 0)
    {
        return 10;
    }
    ::usleep(500000);
    glob_t files{};
    if (::glob("/sys/class/input/event*/device/name", 0, nullptr, &files) == 0)
    {
        for (std::size_t i = 0; i < files.gl_pathc; ++i)
        {
            FILE *file = std::fopen(files.gl_pathv[i], "r");
            if (!file)
            {
                continue;
            }
            char name[128]{};
            if (!std::fgets(name, sizeof(name), file))
            {
                name[0] = '\0';
            }
            std::fclose(file);
            if (std::strncmp(name, "energy-island-qa", 16) == 0)
            {
                int event = -1;
                if (std::sscanf(files.gl_pathv[i], "/sys/class/input/event%d/device/name",
                                &event) == 1)
                {
                    char device[64];
                    std::snprintf(device, sizeof(device), "/dev/input/event%d", event);
                    ::chmod(device, 0666);
                }
            }
        }
    }
    ::globfree(&files);
    ::unlink(kSocket);
    if (::bind(sock, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0 ||
        ::listen(sock, 4) != 0)
    {
        return 11;
    }
    struct sigaction action{};
    action.sa_handler = stop;
    sigemptyset(&action.sa_mask);
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);
    if (FILE *ready = std::fopen("/tmp/energy-island-input.ready", "w"))
    {
        std::fprintf(ready, "%ld\n", static_cast<long>(::getpid()));
        std::fclose(ready);
    }
    while (!stopped)
    {
        const int client = ::accept(sock, nullptr, nullptr);
        if (client < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            break;
        }
        char request[8192]{};
        const auto size = ::read(client, request, sizeof(request) - 1);
        bool missing_target = false;
        if (size > 0)
        {
            char *line = std::strtok(request, "\n");
            while (line && !stopped)
            {
                int type, code, value, delay;
                if (std::sscanf(line, "%d %d %d %d", &type, &code, &value, &delay) == 4)
                {
                    if (type == EV_SYN)
                    {
                        ::usleep(static_cast<useconds_t>(delay) * 1000);
                        line = std::strtok(nullptr, "\n");
                        continue;
                    }
                    if (!game_active() && !(type == EV_KEY && value == 0))
                    {
                        missing_target = true;
                        break;
                    }
                    input_event event{};
                    event.type = static_cast<__u16>(type);
                    event.code = static_cast<__u16>(code);
                    event.value = value;
                    if (::write(fd, &event, sizeof(event)) != sizeof(event))
                    {
                        stopped = 1;
                    }
                    event.type = EV_SYN;
                    event.code = SYN_REPORT;
                    event.value = 0;
                    if (::write(fd, &event, sizeof(event)) != sizeof(event))
                    {
                        stopped = 1;
                    }
                    ::usleep(static_cast<useconds_t>(delay) * 1000);
                }
                line = std::strtok(nullptr, "\n");
            }
        }
        if (missing_target)
        {
            for (int code : buttons)
            {
                input_event event{};
                event.type = EV_KEY;
                event.code = static_cast<__u16>(code);
                if (::write(fd, &event, sizeof(event)) != sizeof(event))
                {
                    stopped = 1;
                }
            }
            input_event event{};
            if (::write(fd, &event, sizeof(event)) != sizeof(event))
            {
                stopped = 1;
            }
        }
        const char *response = missing_target ? "NO TARGET\n" : "OK\n";
        const auto length = std::strlen(response);
        if (::write(client, response, length) != static_cast<ssize_t>(length))
        {
            stopped = 1;
        }
        ::close(client);
    }
    ::ioctl(fd, UI_DEV_DESTROY);
    ::close(fd);
    ::close(sock);
    ::unlink(kSocket);
    ::unlink("/tmp/energy-island-input.ready");
    return 0;
}
