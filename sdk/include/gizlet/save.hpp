#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace gizlet {

/* 相对路径保存在 $GIZLET_SAVE_DIR 下；未设置时退回当前目录的 save/。 */
std::filesystem::path save_path(const std::filesystem::path &name);

/* 原子写入：同目录唯一临时文件、fsync、重命名，必要时创建父目录。 */
bool save_write_at(const std::filesystem::path &path, std::span<const std::byte> data);
std::optional<std::size_t> save_read_at(const std::filesystem::path &path, std::span<std::byte> data);

bool save_write_text(const std::filesystem::path &path, std::string_view text);
std::optional<std::string> save_read_text(const std::filesystem::path &path);

/* 12 字节记录：4 字节签名、版本 1、3 字节保留、小端 32 位分数。 */
using ScoreSignature = std::array<char, 4>;
bool save_high_score(const std::filesystem::path &path, ScoreSignature signature, int score);
std::optional<int> load_high_score(const std::filesystem::path &path, ScoreSignature signature,
                                   int maximum = std::numeric_limits<int>::max());

} // namespace gizlet
