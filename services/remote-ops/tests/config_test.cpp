#include "config.hpp"

#include <filesystem>
#include <print>
#include <string>
#include <string_view>

namespace {

int failures = 0;

void check_impl(bool condition, std::string_view expression, int line)
{
    if (!condition) {
        std::println(stderr, "FAIL {}:{}: {}", __FILE__, line, expression);
        ++failures;
    }
}

#define CHECK(expression) check_impl(static_cast<bool>(expression), #expression, __LINE__)

} // namespace

int main()
{
    using remote_ops::Config;

    Config config = Config::defaults();
    CHECK(config.listen == remote_ops::kDefaultListen);
    CHECK(config.psk.empty());
    CHECK(config.port() == remote_ops::kDefaultPort);
    CHECK(config.validate().has_value());

    auto parsed = Config::parse("listen=127.0.0.1:9000\npsk=secret key\n");
    CHECK(parsed.has_value());
    if (parsed) {
        config = *parsed;
        CHECK(config.listen == "127.0.0.1:9000");
        CHECK(config.psk == "secret key");
        CHECK(config.port() == 9000);
    }

    parsed = Config::parse("# comment\n\nlisten=0.0.0.0:1024\r\n");
    CHECK(parsed.has_value());
    if (parsed) {
        CHECK(parsed->listen == "0.0.0.0:1024");
        CHECK(parsed->psk.empty());
    }

    CHECK(!Config::parse("listen=0.0.0.0:80\n").has_value());
    CHECK(!Config::parse("listen=999.0.0.1:8022\n").has_value());
    CHECK(!Config::parse("listen=0.0.0.0\n").has_value());
    CHECK(!Config::parse("unknown=1\n").has_value());
    CHECK(!Config::parse("listen=0.0.0.0:65536\n").has_value());

    CHECK(Config::parse("listen=0.0.0.0:8022\n").has_value());
    CHECK(!Config::valid_port(1023));
    CHECK(Config::valid_port(1024));
    CHECK(Config::valid_port(65535));
    CHECK(!Config::valid_port(65536));

    parsed = Config::parse("listen=127.0.0.1:8022\n");
    CHECK(parsed.has_value());
    if (parsed) {
        Config updated = *parsed;
        updated.set_port(9999);
        CHECK(updated.listen == "127.0.0.1:9999");
        CHECK(updated.port() == 9999);
    }

    config.psk = "bad\nkey";
    CHECK(!config.validate().has_value());
    config.psk = "bad key";
    CHECK(config.validate().has_value());

    const std::filesystem::path path = "/tmp/remote-ops-config-test";
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    auto loaded_missing = Config::load_file(path);
    CHECK(loaded_missing.has_value());
    if (loaded_missing) {
        CHECK(loaded_missing->listen == remote_ops::kDefaultListen);
        CHECK(loaded_missing->psk.empty());
    }

    config = Config::defaults();
    config.set_port(18022);
    config.psk = "abcXYZ-123";
    CHECK(config.save_file(path).has_value());
    std::error_code error;
    const auto status = std::filesystem::status(path, error);
    CHECK(!error);
    CHECK(status.permissions() == (std::filesystem::perms::owner_read | std::filesystem::perms::owner_write));

    auto loaded = Config::load_file(path);
    CHECK(loaded.has_value());
    if (loaded) {
        CHECK(loaded->listen == "0.0.0.0:18022");
        CHECK(loaded->psk == "abcXYZ-123");
    }
    std::filesystem::remove(path, ignored);

    if (failures != 0) {
        std::println(stderr, "{} configuration test(s) failed", failures);
        return 1;
    }
    std::println("config tests ok");
    return 0;
}
