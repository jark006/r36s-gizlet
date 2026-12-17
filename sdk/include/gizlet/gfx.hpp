#pragma once

#include "gizlet/color.hpp"
#include "gizlet/render_target.hpp"

#include <raylib.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>

namespace gizlet {

enum class FontWeight {
    Regular,
    Bold
};

struct GfxConfig {
    /* 字号 1.0 对应的像素高度（画布坐标）。 */
    int base_font_size = 18;
    /* 固定逻辑画布尺寸，自动等比缩放并居中留黑边；设为 0 则直接使用原生屏幕坐标。 */
    int canvas_width = 640;
    int canvas_height = 480;
    /* 可选字体路径；默认按 GIZLET_FONT_DIR 的 GizletSans、环境变量、宿主系统字体查找。 */
    const char *font_regular{};
    const char *font_bold{};
    /* 可选 Phosphor 图标表；默认 $GIZLET_FONT_DIR/phosphor-icons.json。 */
    const char *icon_map{};
    bool nearest_filter{};
};

struct TextBounds {
    float left{};
    float top{};
    float right{};
    float bottom{};
};

struct ViewInfo {
    float zoom{1.0f};
    float offset_x{};
    float offset_y{};
    /* 每个设计单位对应的物理像素数（缩放 × DPI）。 */
    float pixel_scale{1.0f};
    int screen_width{};
    int screen_height{};
};

/* 2D 绘制封装：固定画布缩放、即时图形、Gizlet Sans 中英文与图标字体。
 *
 * 使用方式（GameLoop 已经负责 BeginDrawing/EndDrawing）：
 *   gfx.begin();
 *   gfx.clear(rgb(0x0d1117));
 *   gfx.rect(...); gfx.text(...);
 *   gfx.end();
 *
 * 文字默认单行，遇到 '\n' 自动换行；所有坐标使用画布坐标（未启用画布时为屏幕坐标）。
 * 新字符在首次绘制时按需栅格化并加入图集，可用 preload_text 提前预热以消除首帧尖峰。 */
class Gfx {
public:
    Gfx();
    ~Gfx();
    Gfx(const Gfx &) = delete;
    Gfx &operator=(const Gfx &) = delete;

    bool init(const GfxConfig &config = {});
    void shutdown();
    bool ready() const;

    /* 在当前活动帧内进入 2D 绘制（计算画布缩放并启用 Camera2D）。 */
    void begin();
    void end();

    void clear(Color color);
    /* 用 color 填充画布外的黑边区域。 */
    void letterbox(Color color);
    void set_offset(float dx, float dy);

    float width() const;
    float height() const;
    const ViewInfo &view() const;

    void rect(float x, float y, float w, float h, Color color);
    void rect_lines(float x, float y, float w, float h, float thickness, Color color);
    void rect_rotated(float center_x, float center_y, float width, float height, float angle,
                      Color color);
    void circle(float center_x, float center_y, float radius, Color color);
    void line(float x1, float y1, float x2, float y2, float thickness, Color color);
    void texture(Texture2D texture, Rectangle source, Rectangle destination, Color tint = WHITE);
    /* 把离屏目标的颜色复制到当前绘制区域（处理 raylib 纹理的上下翻转）。 */
    void draw_target(const RenderTarget *target, float x, float y, float width, float height,
                     Color tint = WHITE);

    void preload_text(std::string_view text, float scale = 1.0f,
                      FontWeight weight = FontWeight::Regular);
    float text_width(float scale, std::string_view text, FontWeight weight = FontWeight::Regular);
    /* 返回文字实际墨迹在画布坐标中的包围盒（相对绘制原点，已乘以缩放）。 */
    TextBounds text_bounds(float scale, std::string_view text,
                           FontWeight weight = FontWeight::Regular);
    void text(float x, float y, float scale, Color color, std::string_view text,
              FontWeight weight = FontWeight::Regular);
    void text_ex(float x, float y, float scale, float spacing, Color color, std::string_view text,
                 FontWeight weight = FontWeight::Regular);
    void text_centered(float center_x, float y, float scale, Color color, std::string_view text,
                       FontWeight weight = FontWeight::Regular);
    void text_right(float right_x, float y, float scale, Color color, std::string_view text,
                    FontWeight weight = FontWeight::Regular);

    std::optional<int> icon_codepoint(std::string_view name) const;
    /* 以 size 像素大小绘制图标；找不到图标名时返回 false。 */
    bool draw_icon(float x, float y, float size, Color color, std::string_view name,
                   FontWeight weight = FontWeight::Regular);

    /* 读取当前帧缓冲并导出截图（在 EndDrawing 之前调用）。 */
    bool screenshot(const char *path) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

/* 读取 UTF-8 码点；非法序列返回 U+FFFD。 */
unsigned int next_codepoint(std::string_view &text);

} // namespace gizlet
