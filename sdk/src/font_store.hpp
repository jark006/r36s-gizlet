#pragma once

#include "gizlet/gfx.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace gizlet::detail {

struct FontPaths {
    std::string regular;
    std::string bold;
};

/* 按 Gizlet Runtime 共享字体 -> 环境变量 -> 应用本地 -> 宿主系统字体的顺序解析字体路径。 */
FontPaths resolve_font_paths(const char *regular, const char *bold);

class FontStore {
public:
    FontStore();
    ~FontStore();
    FontStore(const FontStore &) = delete;
    FontStore &operator=(const FontStore &) = delete;

    bool init(const FontPaths &paths, const char *icon_map_path, bool nearest_filter);
    void shutdown();
    void clear_atlases();

    std::optional<int> icon_codepoint(std::string_view name) const;

    void preload(std::string_view text, float design_size, float pixel_scale, FontWeight weight);
    float text_width(std::string_view text, float design_size, float pixel_scale,
                     FontWeight weight, float spacing);
    TextBounds text_bounds(std::string_view text, float design_size, float pixel_scale,
                           FontWeight weight, float spacing);
    void draw(std::string_view text, float design_size, float pixel_scale, FontWeight weight,
              float spacing, float x, float y, Color color);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace gizlet::detail
