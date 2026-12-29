#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace energy_island {

bool platform_web_ready();
bool platform_web_active();
// nullopt 且 load_failed=false 才表示没有该档；读取失败必须保护原档。
std::optional<std::string> platform_web_load(std::string_view key);
bool platform_web_load_failed();
// true 表示提交给官方 storage，宿主协议没有落盘确认接口。
bool platform_web_save(std::string_view key, std::string_view snapshot);

} // namespace energy_island
