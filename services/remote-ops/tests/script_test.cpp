#include "script.hpp"

#include <print>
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
    using remote_ops::Key;
    using remote_ops::ScriptRunner;
    using remote_ops::parse_script;

    const auto steps = parse_script(" wait:2 , up,shot:/tmp/a.png;quit\nunknown");
    CHECK(steps.size() == 4);

    ScriptRunner runner{steps};
    CHECK(!runner.empty());
    CHECK(!runner.next_key().has_value());
    CHECK(!runner.next_key().has_value());
    CHECK(!runner.next_key().has_value());
    CHECK(runner.next_key() == Key::Up);
    CHECK(!runner.next_key().has_value());
    CHECK(runner.take_screenshot() == std::filesystem::path{"/tmp/a.png"});
    CHECK(!runner.take_screenshot().has_value());
    CHECK(!runner.next_key().has_value());
    CHECK(runner.quit_requested());

    CHECK(parse_script("").empty());
    CHECK(parse_script(" , ; \n").empty());

    if (failures != 0) {
        std::println(stderr, "{} script test(s) failed", failures);
        return 1;
    }
    std::println("script tests ok");
    return 0;
}
