#include "gizlet/save.hpp"

#include "gizlet/env.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <system_error>
#include <unistd.h>

namespace gizlet {
namespace {

class TemporarySave {
public:
    explicit TemporarySave(const std::filesystem::path &destination)
        : path_(destination.native() + ".tmp.XXXXXX"), fd_(mkstemp(path_.data()))
    {
    }

    ~TemporarySave()
    {
        if (fd_ >= 0) {
            ::close(fd_);
        }
        if (created_ && !path_.empty()) {
            ::unlink(path_.c_str());
        }
    }

    TemporarySave(const TemporarySave &) = delete;
    TemporarySave &operator=(const TemporarySave &) = delete;

    bool write(std::span<const std::byte> data)
    {
        if (fd_ < 0) {
            return false;
        }
        while (!data.empty()) {
            constexpr auto limit = static_cast<std::size_t>(std::numeric_limits<ssize_t>::max());
            const auto written = ::write(fd_, data.data(), std::min(data.size(), limit));
            if (written < 0 && errno == EINTR) {
                continue;
            }
            if (written <= 0) {
                return false;
            }
            data = data.subspan(static_cast<std::size_t>(written));
        }
        return fsync(fd_) == 0;
    }

    bool publish(const std::filesystem::path &destination)
    {
        const int result = ::close(fd_);
        fd_ = -1;
        if (result != 0) {
            return false;
        }
        std::error_code error;
        std::filesystem::rename(path_, destination, error);
        if (error) {
            return false;
        }
        path_.clear();
        return true;
    }

private:
    std::string path_;
    int fd_;
    const bool created_ = fd_ >= 0;
};

constexpr std::size_t kScoreRecordSize = 12;

} // namespace

std::filesystem::path save_path(const std::filesystem::path &name)
{
    if (name.empty() || name.is_absolute()) {
        return name;
    }
    const auto *directory = env_string("GIZLET_SAVE_DIR");
    const std::filesystem::path root{directory != nullptr ? directory : "save"};
    std::error_code error;
    std::filesystem::create_directories(root, error);
    return root / name;
}

bool save_write_at(const std::filesystem::path &path, std::span<const std::byte> data)
{
    if (path.empty()) {
        return false;
    }
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        std::error_code error;
        std::filesystem::create_directories(parent, error);
        if (error) {
            return false;
        }
    }
    TemporarySave temporary(path);
    return temporary.write(data) && temporary.publish(path);
}

std::optional<std::size_t> save_read_at(const std::filesystem::path &path, std::span<std::byte> data)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return std::nullopt;
    }
    const auto length = file.tellg();
    if (length < 0 || static_cast<std::uintmax_t>(length) > data.size()) {
        return std::nullopt;
    }
    file.seekg(0);
    if (length > 0) {
        file.read(reinterpret_cast<char *>(data.data()), length);
    }
    if (!file || file.peek() != std::char_traits<char>::eof() || file.bad()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(length);
}

bool save_write_text(const std::filesystem::path &path, std::string_view text)
{
    return save_write_at(path, std::as_bytes(std::span<const char>{text.data(), text.size()}));
}

std::optional<std::string> save_read_text(const std::filesystem::path &path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::nullopt;
    }
    std::string text;
    file.seekg(0, std::ios::end);
    const auto length = file.tellg();
    if (length < 0 || length > static_cast<std::streamoff>(64U * 1024U * 1024U)) {
        return std::nullopt;
    }
    text.resize(static_cast<std::size_t>(length));
    file.seekg(0);
    if (!text.empty()) {
        file.read(text.data(), static_cast<std::streamsize>(text.size()));
    }
    if (!file) {
        return std::nullopt;
    }
    return text;
}

bool save_high_score(const std::filesystem::path &path, ScoreSignature signature, int score)
{
    if (score < 0) {
        return false;
    }
    std::array<std::byte, kScoreRecordSize> record{};
    const auto magic = std::as_bytes(std::span{signature});
    std::ranges::copy(magic, record.begin());
    record[4] = std::byte{1};
    const auto value = static_cast<std::uint32_t>(score);
    for (std::size_t i = 0; i < 4; ++i) {
        record[8 + i] = static_cast<std::byte>((value >> (i * 8)) & 0xffu);
    }
    return save_write_at(path, record);
}

std::optional<int> load_high_score(const std::filesystem::path &path, ScoreSignature signature,
                                   int maximum)
{
    std::array<std::byte, kScoreRecordSize> record{};
    if (save_read_at(path, record) != record.size() ||
        !std::ranges::equal(std::as_bytes(std::span{signature}), std::span{record}.first<4>()) ||
        record[4] != std::byte{1} || record[5] != std::byte{} || record[6] != std::byte{} ||
        record[7] != std::byte{}) {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        value |= std::to_integer<std::uint32_t>(record[8 + i]) << (i * 8);
    }
    if (maximum < 0 || value > static_cast<std::uint32_t>(maximum)) {
        return std::nullopt;
    }
    return static_cast<int>(value);
}

} // namespace gizlet
