#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace remote_ops_installer {

inline constexpr std::uint16_t kDefaultPort = 18023;
inline constexpr std::uint64_t kMaxPackageBytes = 2ULL * 1024ULL * 1024ULL * 1024ULL;
inline constexpr std::size_t kMaxHeadBytes = 16U * 1024U;
inline constexpr std::size_t kMaxLinkBytes = 8U * 1024U;

struct RequestHead {
    std::string method;
    std::string target;
    std::uint64_t content_length = 0;
    bool has_content_length = false;
    bool chunked = false;
};

[[nodiscard]] std::string trim(std::string_view value);
[[nodiscard]] std::string lowercase(std::string_view value);
[[nodiscard]] std::string percent_decode(std::string_view value);
[[nodiscard]] std::string sanitize_filename(std::string_view raw);
[[nodiscard]] std::string json_escape(std::string_view value);
[[nodiscard]] bool has_gzl_extension(std::string_view filename);
[[nodiscard]] std::optional<RequestHead> parse_request_head(std::string_view head);
[[nodiscard]] std::string http_response(int status, std::string_view reason, std::string_view content_type,
                                         std::string_view body);
[[nodiscard]] std::string json_result(bool ok, std::string_view action, int exit_code, std::string_view message);

struct TargetParts {
    std::string path;
    std::string query;
};

[[nodiscard]] TargetParts split_target(std::string_view target);
[[nodiscard]] bool query_flag(std::string_view query, std::string_view name);

} // namespace remote_ops_installer
