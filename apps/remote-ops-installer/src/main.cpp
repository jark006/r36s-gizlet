#include "install_protocol.hpp"
#include "install_server.hpp"
#include "self_test.hpp"

#include "gizlet/gizlet.hpp"

#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#ifndef INSTALLER_VERSION
#define INSTALLER_VERSION "dev"
#endif

namespace {

constexpr std::string_view kVersion = INSTALLER_VERSION;

struct AppOptions {
    bool self_test = false;
    bool show_help = false;
    bool show_version = false;
    std::uint16_t port = remote_ops_installer::kDefaultPort;
    bool port_set = false;
    std::filesystem::path home_dir = "/home";
    std::string gizlet_bin = "gizlet";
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

[[nodiscard]] AppOptions parse_options(int argc, char **argv)
{
    AppOptions options;
    if (const auto env = environment("REMOTE_OPS_INSTALLER_PORT")) {
        std::uint16_t port = 0;
        if (parse_port(*env, port)) {
            options.port = port;
            options.port_set = true;
        }
    }
    if (const auto env = environment("REMOTE_OPS_INSTALLER_HOME")) {
        options.home_dir = std::filesystem::path{*env};
    }
    if (const auto env = environment("REMOTE_OPS_INSTALLER_GIZLET")) {
        options.gizlet_bin = std::string{*env};
    }
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument{argv[index]};
        if (argument == "--self-test") {
            options.self_test = true;
        } else if (argument == "--help" || argument == "-h") {
            options.show_help = true;
        } else if (argument == "--version") {
            options.show_version = true;
        } else if (argument == "--port" && index + 1 < argc) {
            std::uint16_t port = 0;
            if (parse_port(argv[++index], port)) {
                options.port = port;
                options.port_set = true;
            } else {
                std::fprintf(stderr, "remote-ops-installer: invalid --port value\n");
            }
        } else if (argument == "--home" && index + 1 < argc) {
            options.home_dir = std::filesystem::path{argv[++index]};
        } else if (argument == "--gizlet" && index + 1 < argc) {
            options.gizlet_bin = argv[++index];
        } else {
            std::fprintf(stderr, "remote-ops-installer: ignoring unknown argument %.*s\n",
                         static_cast<int>(argument.size()), argument.data());
        }
    }
    return options;
}

void print_usage(const char *program)
{
    std::printf(
        "usage: %s [--port N] [--home DIR] [--gizlet PATH]\n"
        "  env REMOTE_OPS_INSTALLER_PORT    listen port on 127.0.0.1 (default %u)\n"
        "  env REMOTE_OPS_INSTALLER_HOME    folder that contains the staging folder (default /home)\n"
        "  env REMOTE_OPS_INSTALLER_GIZLET  gizlet executable (default gizlet)\n"
        "  --self-test                      run protocol checks without opening a window\n"
        "  --version / --help\n",
        program, static_cast<unsigned>(remote_ops_installer::kDefaultPort));
}

[[nodiscard]] std::string fit_text(gizlet::Gfx &gfx, float scale, std::string_view text,
                                   float max_width)
{
    if (text.empty() || gfx.text_width(scale, text) <= max_width) {
        return std::string{text};
    }
    constexpr std::string_view kEllipsis = "...";
    const float ellipsis_width = gfx.text_width(scale, kEllipsis);
    std::string best;
    std::string_view rest = text;
    while (!rest.empty()) {
        (void)gizlet::next_codepoint(rest);
        const std::size_t consumed = text.size() - rest.size();
        std::string candidate{text.substr(0, consumed)};
        if (gfx.text_width(scale, candidate) + ellipsis_width > max_width) {
            break;
        }
        best = std::move(candidate);
    }
    return best + std::string{kEllipsis};
}

struct Colors {
    static constexpr Color background = gizlet::rgb(0x0d1117);
    static constexpr Color panel = gizlet::rgb(0x161b22);
    static constexpr Color border = gizlet::rgb(0x30363d);
    static constexpr Color text = gizlet::rgb(0xe6edf3);
    static constexpr Color dim = gizlet::rgb(0x8b949e);
    static constexpr Color accent = gizlet::rgb(0x1f6feb);
    static constexpr Color green = gizlet::rgb(0x3fb950);
    static constexpr Color yellow = gizlet::rgb(0xd29922);
    static constexpr Color red = gizlet::rgb(0xf85149);
};

void draw_dashboard(gizlet::Gfx &gfx, const remote_ops_installer::Snapshot &snapshot,
                    std::uint16_t port, bool chinese)
{
    gfx.clear(Colors::background);

    gfx.text(24.0f, 14.0f, 1.8f, Colors::text,
             chinese ? "RemoteOps 安装器" : "RemoteOps Installer", gizlet::FontWeight::Bold);
    gfx.text_right(616.0f, 24.0f, 0.78f, Colors::dim, std::format("v{}", kVersion));

    gfx.rect(24.0f, 64.0f, 592.0f, 92.0f, Colors::panel);
    gfx.rect_lines(24.0f, 64.0f, 592.0f, 92.0f, 1.0f, Colors::border);
    gfx.text(40.0f, 72.0f, 0.7f, Colors::dim, chinese ? "状态" : "Status");
    gfx.text_right(600.0f, 72.0f, 0.7f, Colors::dim, std::format("127.0.0.1:{}", port));

    Color phase_color = Colors::green;
    std::string phase_text;
    if (snapshot.phase == remote_ops_installer::Phase::Receiving) {
        phase_color = Colors::accent;
        phase_text = chinese ? "正在接收安装包…" : "Receiving package...";
    } else if (snapshot.phase == remote_ops_installer::Phase::WaitingConfirmation) {
        phase_color = Colors::yellow;
        phase_text = chinese ? "请在掌机上按提示确认…" : "Confirm on the handheld...";
    } else {
        phase_color = Colors::green;
        phase_text = chinese ? "等待安装请求" : "Waiting for install requests";
    }
    gfx.circle(48.0f, 117.0f, 6.0f, phase_color);
    gfx.text(64.0f, 100.0f, 1.12f, phase_color, phase_text, gizlet::FontWeight::Bold);
    if (!snapshot.detail.empty()) {
        gfx.text(64.0f, 130.0f, 0.72f, Colors::dim, fit_text(gfx, 0.72f, snapshot.detail, 520.0f));
    }

    gfx.rect(24.0f, 170.0f, 592.0f, 196.0f, Colors::panel);
    gfx.rect_lines(24.0f, 170.0f, 592.0f, 196.0f, 1.0f, Colors::border);
    gfx.text(40.0f, 180.0f, 1.1f, Colors::text, chinese ? "使用说明" : "How to use",
             gizlet::FontWeight::Bold);
    const std::vector<std::string> lines = chinese
        ? std::vector<std::string>{
              "1. 首次使用：在启动器按 Y 打开本应用详情，开启“管理软件包”权限。",
              "2. 通过 RemoteOps 执行安装命令：",
              "   $GIZLET_SERVICE_DIR/bin/remote-ops-install /path/game.gzl",
              "   $GIZLET_SERVICE_DIR/bin/remote-ops-install --store <商店链接>",
              "3. 按屏幕顶部确认条提示的方向键序列和 A 完成安装。",
              "4. 安装完成后按 B 退出本应用。",
          }
        : std::vector<std::string>{
              "1. First time: press Y on this app in the Launcher, enable Manage packages.",
              "2. Run an install command through RemoteOps:",
              "   $GIZLET_SERVICE_DIR/bin/remote-ops-install /path/game.gzl",
              "   $GIZLET_SERVICE_DIR/bin/remote-ops-install --store <store link>",
              "3. Press the arrow sequence and A shown on the confirmation bar.",
              "4. Press B to exit this app when done.",
          };
    float y = 212.0f;
    for (std::size_t index = 0; index < lines.size(); ++index) {
        const bool command = index == 2 || index == 3;
        gfx.text(40.0f, y, 0.78f, command ? Colors::accent : Colors::text,
                 fit_text(gfx, 0.78f, lines[index], 560.0f));
        y += 23.5f;
    }

    gfx.rect(24.0f, 380.0f, 592.0f, 76.0f, Colors::panel);
    gfx.rect_lines(24.0f, 380.0f, 592.0f, 76.0f, 1.0f, Colors::border);
    gfx.text(40.0f, 386.0f, 0.66f, Colors::dim, chinese ? "最近请求" : "Recent requests");
    if (snapshot.history.empty()) {
        gfx.text(40.0f, 410.0f, 0.75f, Colors::dim, chinese ? "暂无" : "None");
    } else {
        const std::size_t start =
            snapshot.history.size() > 3 ? snapshot.history.size() - 3 : 0;
        float line_y = 410.0f;
        for (std::size_t index = start; index < snapshot.history.size(); ++index) {
            const auto &entry = snapshot.history[index];
            gfx.circle(44.0f, line_y + 7.0f, 3.0f, entry.ok ? Colors::green : Colors::red);
            gfx.text(54.0f, line_y, 0.72f, entry.ok ? Colors::text : Colors::red,
                     fit_text(gfx, 0.72f, entry.summary, 548.0f));
            line_y += 18.0f;
        }
    }

    gfx.text_centered(320.0f, 461.0f, 0.72f, Colors::dim, chinese ? "B 退出" : "B Exit");
}

} // namespace

int main(int argc, char **argv)
{
    AppOptions options = parse_options(argc, argv);
    if (options.show_help) {
        print_usage(argv[0]);
        return 0;
    }
    if (options.show_version) {
        std::printf("remote-ops-installer %.*s\n", static_cast<int>(kVersion.size()), kVersion.data());
        return 0;
    }
    if (options.self_test) {
        const bool ok = remote_ops_installer::run_self_test();
        if (ok) {
            std::printf("remote-ops-installer: self-test ok (version=%.*s)\n",
                        static_cast<int>(kVersion.size()), kVersion.data());
        }
        return ok ? 0 : 1;
    }

    const bool chinese = gizlet::prefer_chinese();
    auto state = std::make_shared<remote_ops_installer::InstallerState>();
    remote_ops_installer::ServerOptions server_options;
    server_options.port = options.port;
    server_options.home_dir = options.home_dir;
    server_options.gizlet_bin = options.gizlet_bin;
    remote_ops_installer::InstallerServer server{server_options, state};
    std::string server_error;
    if (!server.start(server_error)) {
        std::fprintf(stderr, "remote-ops-installer: %s\n", server_error.c_str());
        return 1;
    }

    gizlet::DisplayConfig display_config;
    display_config.title = chinese ? "RemoteOps 安装器" : "RemoteOps Installer";
    display_config.target_fps = 30;
    gizlet::Display display;
    if (!display.open(display_config)) {
        std::fprintf(stderr, "remote-ops-installer: cannot open display\n");
        server.stop();
        return 1;
    }
    gizlet::Gfx gfx;
    if (!gfx.init()) {
        std::fprintf(stderr, "remote-ops-installer: cannot initialize fonts\n");
        server.stop();
        return 1;
    }
    gfx.preload_text("RemoteOps 安装器 RemoteOps Installer 状态 Status 使用说明 How to use 最近请求 Recent requests 暂无 None B 退出 B Exit", 0.8f);

    const gizlet::RunOptions run_options = gizlet::run_options();
    gizlet::GameLoop loop{run_options, display};
    const auto result = loop.run(
        [&](const gizlet::Input &input, const gizlet::Clock &, float) {
            if (gizlet::action_pressed(input, gizlet::Action::Back)) {
                return true;
            }
            const remote_ops_installer::Snapshot snapshot = state->snapshot();
            gfx.begin();
            draw_dashboard(gfx, snapshot, server.port(), chinese);
            gfx.end();
            return false;
        });

    server.stop();
    return result.screenshot_ok ? 0 : 1;
}
