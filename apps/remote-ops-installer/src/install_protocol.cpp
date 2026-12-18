#include "install_protocol.hpp"

#include <cctype>
#include <charconv>
#include <format>

namespace remote_ops_installer {
namespace {

[[nodiscard]] int hex_value(char value) noexcept
{
    if (value >= '0' && value <= '9') {
        return value - '0';
    }
    if (value >= 'a' && value <= 'f') {
        return value - 'a' + 10;
    }
    if (value >= 'A' && value <= 'F') {
        return value - 'A' + 10;
    }
    return -1;
}

[[nodiscard]] bool header_name_equals(std::string_view name, std::string_view expected) noexcept
{
    if (name.size() != expected.size()) {
        return false;
    }
    for (std::size_t index = 0; index < name.size(); ++index) {
        const auto left = static_cast<unsigned char>(name[index]);
        const auto right = static_cast<unsigned char>(expected[index]);
        if (std::tolower(left) != std::tolower(right)) {
            return false;
        }
    }
    return true;
}

} // namespace

std::string trim(std::string_view value)
{
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' || value.front() == '\r' ||
                              value.front() == '\n')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '\r' ||
                              value.back() == '\n')) {
        value.remove_suffix(1);
    }
    return std::string{value};
}

std::string lowercase(std::string_view value)
{
    std::string result;
    result.reserve(value.size());
    for (const char character : value) {
        result.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
    }
    return result;
}

std::string percent_decode(std::string_view value)
{
    std::string result;
    result.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (value[index] == '%' && index + 2 < value.size()) {
            const int high = hex_value(value[index + 1]);
            const int low = hex_value(value[index + 2]);
            if (high >= 0 && low >= 0) {
                result.push_back(static_cast<char>((high << 4) | low));
                index += 2;
                continue;
            }
        }
        result.push_back(value[index]);
    }
    return result;
}

std::string sanitize_filename(std::string_view raw)
{
    std::string name;
    name.reserve(raw.size());
    for (const char character : raw) {
        const auto byte = static_cast<unsigned char>(character);
        if (std::isalnum(byte) != 0 || character == '.' || character == '_' || character == '-') {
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
    const std::string lowered = lowercase(name);
    if (!lowered.ends_with(".gzl") || name.size() <= 4) {
        name = "package.gzl";
    }
    return name;
}

std::string json_escape(std::string_view value)
{
    std::string result;
    result.reserve(value.size() + 16);
    for (const char character : value) {
        switch (character) {
        case '"':
            result += "\\\"";
            break;
        case '\\':
            result += "\\\\";
            break;
        case '\b':
            result += "\\b";
            break;
        case '\f':
            result += "\\f";
            break;
        case '\n':
            result += "\\n";
            break;
        case '\r':
            result += "\\r";
            break;
        case '\t':
            result += "\\t";
            break;
        default: {
            const auto byte = static_cast<unsigned char>(character);
            if (byte < 0x20U) {
                result += std::format("\\u{:04x}", static_cast<unsigned>(byte));
            } else {
                result.push_back(character);
            }
            break;
        }
        }
    }
    return result;
}

bool has_gzl_extension(std::string_view filename)
{
    return lowercase(filename).ends_with(".gzl");
}

std::optional<RequestHead> parse_request_head(std::string_view head)
{
    const std::size_t line_end = head.find("\r\n");
    if (line_end == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view request_line = head.substr(0, line_end);
    const std::size_t first_space = request_line.find(' ');
    const std::size_t second_space =
        first_space == std::string_view::npos ? std::string_view::npos : request_line.find(' ', first_space + 1);
    if (first_space == std::string_view::npos || second_space == std::string_view::npos ||
        request_line.find(' ', second_space + 1) != std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view method = request_line.substr(0, first_space);
    const std::string_view target = request_line.substr(first_space + 1, second_space - first_space - 1);
    const std::string_view version = request_line.substr(second_space + 1);
    if (method.empty() || target.empty() || !version.starts_with("HTTP/1.")) {
        return std::nullopt;
    }

    RequestHead parsed;
    parsed.method = std::string{method};
    parsed.target = std::string{target};

    std::size_t offset = line_end + 2;
    while (offset < head.size()) {
        const std::size_t end = head.find("\r\n", offset);
        if (end == std::string_view::npos || end == offset) {
            break;
        }
        const std::string_view line = head.substr(offset, end - offset);
        const std::size_t colon = line.find(':');
        if (colon != std::string_view::npos) {
            const std::string name = trim(line.substr(0, colon));
            const std::string value = trim(line.substr(colon + 1));
            if (header_name_equals(name, "content-length")) {
                if (parsed.has_content_length) {
                    return std::nullopt;
                }
                std::uint64_t length = 0;
                const auto result =
                    std::from_chars(value.data(), value.data() + value.size(), length);
                if (result.ec != std::errc{} || result.ptr != value.data() + value.size()) {
                    return std::nullopt;
                }
                parsed.content_length = length;
                parsed.has_content_length = true;
            } else if (header_name_equals(name, "transfer-encoding")) {
                if (lowercase(value) != "identity") {
                    parsed.chunked = true;
                }
            }
        }
        offset = end + 2;
    }
    return parsed;
}

std::string http_response(int status, std::string_view reason, std::string_view content_type,
                          std::string_view body)
{
    return std::format("HTTP/1.1 {} {}\r\nContent-Type: {}\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{}",
                       status, reason, content_type, body.size(), body);
}

std::string json_result(bool ok, std::string_view action, int exit_code, std::string_view message)
{
    return std::format("{{\"ok\":{},\"action\":\"{}\",\"exit_code\":{},\"message\":\"{}\"}}",
                       ok ? "true" : "false", json_escape(action), exit_code, json_escape(message));
}

TargetParts split_target(std::string_view target)
{
    const std::size_t question = target.find('?');
    if (question == std::string_view::npos) {
        return TargetParts{std::string{target}, {}};
    }
    return TargetParts{std::string{target.substr(0, question)}, std::string{target.substr(question + 1)}};
}

bool query_flag(std::string_view query, std::string_view name)
{
    std::size_t offset = 0;
    while (offset <= query.size()) {
        const std::size_t end = query.find('&', offset);
        const std::string_view part = end == std::string_view::npos ? query.substr(offset) : query.substr(offset, end - offset);
        const std::string_view key = part.substr(0, part.find('='));
        const std::string_view value = part.find('=') == std::string_view::npos ? std::string_view{} : part.substr(part.find('=') + 1);
        if (key == name && (value == "1" || value == "true" || value == "yes")) {
            return true;
        }
        if (end == std::string_view::npos) {
            break;
        }
        offset = end + 1;
    }
    return false;
}

} // namespace remote_ops_installer
