#include "self_test.hpp"

#include "install_protocol.hpp"

#include <cstdio>
#include <string>
#include <string_view>

namespace remote_ops_installer {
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

} // namespace

bool run_self_test()
{
    failures = 0;

    CHECK(trim(" \t hello \r\n") == "hello");
    CHECK(lowercase("AbC.GzL") == "abc.gzl");
    CHECK(percent_decode("%E6%B8%B8%E6%88%8F.gzl") == "游戏.gzl");
    CHECK(sanitize_filename("../../evil name.gzl") == "_.._evil_name.gzl");
    CHECK(sanitize_filename("../../evil.gzl") == "_.._evil.gzl");
    CHECK(sanitize_filename("Game v1.2.GZL") == "Game_v1.2.GZL");
    CHECK(sanitize_filename("") == "package.gzl");
    CHECK(sanitize_filename("notes.txt") == "package.gzl");
    CHECK(has_gzl_extension("Game.GZL"));
    CHECK(!has_gzl_extension("game.tar.gz"));
    CHECK(json_escape("a\"b\\c\n") == "a\\\"b\\\\c\\n");

    const auto parsed = parse_request_head(
        "PUT /install/game.gzl HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 123\r\n\r\n");
    CHECK(parsed.has_value());
    if (parsed) {
        CHECK(parsed->method == "PUT");
        CHECK(parsed->target == "/install/game.gzl");
        CHECK(parsed->has_content_length);
        CHECK(parsed->content_length == 123);
        CHECK(!parsed->chunked);
    }
    const auto chunked = parse_request_head(
        "POST /store-install HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n");
    CHECK(chunked.has_value() && chunked->chunked);
    CHECK(!parse_request_head("GET / HTTP/1.1\r\nContent-Length: abc\r\n\r\n").has_value());
    CHECK(!parse_request_head("broken").has_value());

    const TargetParts target = split_target("/store-install?dev=1");
    CHECK(target.path == "/store-install");
    CHECK(query_flag(target.query, "dev"));
    CHECK(!query_flag(target.query, "stable"));
    CHECK(split_target("/status").query.empty());

    const std::string response = json_result(true, "install-local", 0, "installed game.gzl");
    CHECK(response.find("\"ok\":true") != std::string::npos);
    CHECK(response.find("\"exit_code\":0") != std::string::npos);

    if (failures != 0) {
        std::fprintf(stderr, "remote-ops-installer: %d self-test(s) failed\n", failures);
        return false;
    }
    return true;
}

} // namespace remote_ops_installer
