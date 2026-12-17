#pragma once

#include <string>
#include <string_view>

namespace gizlet {

/* 读取整数环境变量；未设置、为空、解析失败或超出 [minimum, maximum] 时返回 fallback。 */
int env_int(const char *name, int fallback, int minimum, int maximum);

/* 环境变量已设置且值不为 "0" 时为 true。 */
bool env_flag(const char *name);

/* 环境变量非空时返回其值，否则返回 nullptr。 */
const char *env_string(const char *name);

/* GIZLET_LANG 的界面语言："en" 或 "zh"；与 Gizlet 示例一致，未指定或非 en 默认中文。 */
std::string language();
bool prefer_chinese();

/* 应用包目录：GIZLET_APP_DIR，否则当前工作目录 "."。 */
std::string app_dir();

/* 按 GIZLET_APP_DIR、当前目录、可执行文件目录的顺序查找资源，返回存在的路径；
 * 都不存在时返回 app_dir() / relative。 */
std::string asset_path(std::string_view relative);

bool file_exists(const std::string &path);

} // namespace gizlet
