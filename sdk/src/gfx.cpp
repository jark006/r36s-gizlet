#include "gizlet/gfx.hpp"

#include "gizlet/env.hpp"
#include "font_store.hpp"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

namespace gizlet {

unsigned int next_codepoint(std::string_view &text)
{
    if (text.empty()) {
        return 0;
    }
    const auto byte = static_cast<unsigned char>(text[0]);
    auto continuation = [](unsigned char value) { return (value & 0xc0u) == 0x80u; };
    if (byte < 0x80u) {
        text.remove_prefix(1);
        return byte;
    }
    int length = 0;
    unsigned int codepoint = 0;
    unsigned int minimum = 0;
    if ((byte & 0xe0u) == 0xc0u) {
        length = 2;
        codepoint = byte & 0x1fu;
        minimum = 0x80u;
    } else if ((byte & 0xf0u) == 0xe0u) {
        length = 3;
        codepoint = byte & 0x0fu;
        minimum = 0x800u;
    } else if ((byte & 0xf8u) == 0xf0u) {
        length = 4;
        codepoint = byte & 0x07u;
        minimum = 0x10000u;
    } else {
        text.remove_prefix(1);
        return 0xfffdu;
    }
    if (text.size() < static_cast<std::size_t>(length)) {
        text.remove_prefix(1);
        return 0xfffdu;
    }
    for (int i = 1; i < length; ++i) {
        const auto next = static_cast<unsigned char>(text[static_cast<std::size_t>(i)]);
        if (!continuation(next)) {
            text.remove_prefix(1);
            return 0xfffdu;
        }
        codepoint = (codepoint << 6) | (next & 0x3fu);
    }
    if (codepoint < minimum || codepoint > 0x10ffffu ||
        (codepoint >= 0xd800u && codepoint <= 0xdfffu)) {
        text.remove_prefix(1);
        return 0xfffdu;
    }
    text.remove_prefix(static_cast<std::size_t>(length));
    return codepoint;
}

namespace {

std::string encode_codepoint(unsigned int codepoint)
{
    std::string out;
    if (codepoint < 0x80u) {
        out.push_back(static_cast<char>(codepoint));
    } else if (codepoint < 0x800u) {
        out.push_back(static_cast<char>(0xc0u | (codepoint >> 6)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3fu)));
    } else if (codepoint < 0x10000u) {
        out.push_back(static_cast<char>(0xe0u | (codepoint >> 12)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3fu)));
    } else {
        out.push_back(static_cast<char>(0xf0u | (codepoint >> 18)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 12) & 0x3fu)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3fu)));
    }
    return out;
}

bool export_screen(const char *path)
{
    if (path == nullptr || *path == '\0') {
        return false;
    }
    Image image = LoadImageFromScreen();
    if (image.data == nullptr) {
        return false;
    }
    std::filesystem::path target{path};
    if (!target.is_absolute()) {
        std::error_code error;
        const auto absolute = std::filesystem::absolute(target, error);
        if (!error) {
            target = absolute;
        }
    }
    const std::string filename = target.string();
    const bool ok = ExportImage(image, filename.c_str());
    UnloadImage(image);
    return ok;
}

} // namespace

struct Gfx::Impl {
    bool ready{};
    GfxConfig config{};
    detail::FontStore fonts;
    ViewInfo view{};
    float width{640.0f};
    float height{480.0f};
    float offset_x{};
    float offset_y{};
    float last_pixel_scale{-1.0f};
    bool canvas{true};
    bool begun{};

    void update_view()
    {
        int sw = GetScreenWidth();
        int sh = GetScreenHeight();
        if (sw <= 0 || sh <= 0) {
            sw = config.canvas_width > 0 ? config.canvas_width : 640;
            sh = config.canvas_height > 0 ? config.canvas_height : 480;
        }
        const float dpi = std::max(GetWindowScaleDPI().x, 1.0f);
        view.screen_width = sw;
        view.screen_height = sh;
        if (canvas && config.canvas_width > 0 && config.canvas_height > 0) {
            width = static_cast<float>(config.canvas_width);
            height = static_cast<float>(config.canvas_height);
            const float sx = sw > 0 ? static_cast<float>(sw) / width : 1.0f;
            const float sy = sh > 0 ? static_cast<float>(sh) / height : 1.0f;
            view.zoom = std::max(std::min(sx, sy), 0.01f);
            view.offset_x = std::floor((static_cast<float>(sw) - width * view.zoom) * 0.5f);
            view.offset_y = std::floor((static_cast<float>(sh) - height * view.zoom) * 0.5f);
        } else {
            width = static_cast<float>(std::max(sw, 1));
            height = static_cast<float>(std::max(sh, 1));
            view.zoom = 1.0f;
            view.offset_x = 0.0f;
            view.offset_y = 0.0f;
        }
        view.pixel_scale = view.zoom * dpi;
        if (last_pixel_scale < 0.0f || std::abs(view.pixel_scale - last_pixel_scale) > 0.01f) {
            fonts.clear_atlases();
            last_pixel_scale = view.pixel_scale;
        }
    }
};

Gfx::Gfx()
    : impl_(std::make_unique<Impl>())
{
}

Gfx::~Gfx()
{
    shutdown();
}

bool Gfx::init(const GfxConfig &config)
{
    if (impl_ == nullptr) {
        return false;
    }
    shutdown();
    impl_ = std::make_unique<Impl>();
    impl_->config = config;
    impl_->config.base_font_size = std::clamp(config.base_font_size, 6, 96);
    impl_->canvas = config.canvas_width > 0 && config.canvas_height > 0;

    const auto paths = detail::resolve_font_paths(config.font_regular, config.font_bold);
    bool nearest = config.nearest_filter;
    if (const char *filter = env_string("GIZLET_FONT_FILTER")) {
        nearest = nearest || std::string_view{filter} == "nearest";
    }
    if (!impl_->fonts.init(paths, config.icon_map, nearest)) {
        return false;
    }
    impl_->update_view();
    impl_->ready = true;
    return true;
}

void Gfx::shutdown()
{
    if (impl_ == nullptr) {
        return;
    }
    if (impl_->begun) {
        EndMode2D();
        impl_->begun = false;
    }
    impl_->fonts.shutdown();
    impl_->ready = false;
}

bool Gfx::ready() const
{
    return impl_ != nullptr && impl_->ready;
}

void Gfx::begin()
{
    if (impl_ == nullptr || !impl_->ready) {
        return;
    }
    impl_->update_view();
    impl_->offset_x = 0.0f;
    impl_->offset_y = 0.0f;
    Camera2D camera{};
    camera.offset = Vector2{impl_->view.offset_x, impl_->view.offset_y};
    camera.target = Vector2{0.0f, 0.0f};
    camera.rotation = 0.0f;
    camera.zoom = impl_->view.zoom;
    BeginMode2D(camera);
    impl_->begun = true;
}

void Gfx::end()
{
    if (impl_ != nullptr && impl_->begun) {
        EndMode2D();
        impl_->begun = false;
    }
}

void Gfx::clear(Color color)
{
    ClearBackground(color);
}

void Gfx::letterbox(Color color)
{
    if (impl_ == nullptr || !impl_->canvas) {
        return;
    }
    const ViewInfo &view = impl_->view;
    const float zoom = view.zoom;
    if (zoom <= 0.0f) {
        return;
    }
    const float left = -static_cast<float>(view.offset_x) / zoom;
    const float top = -static_cast<float>(view.offset_y) / zoom;
    const float right =
        (static_cast<float>(view.screen_width) - static_cast<float>(view.offset_x)) / zoom;
    const float bottom =
        (static_cast<float>(view.screen_height) - static_cast<float>(view.offset_y)) / zoom;
    DrawRectangleRec(Rectangle{left, top, right - left, -top}, color);
    DrawRectangleRec(Rectangle{left, impl_->height, right - left, bottom - impl_->height}, color);
    DrawRectangleRec(Rectangle{left, 0.0f, -left, impl_->height}, color);
    DrawRectangleRec(Rectangle{impl_->width, 0.0f, right - impl_->width, impl_->height}, color);
}

void Gfx::set_offset(float dx, float dy)
{
    if (impl_ != nullptr) {
        impl_->offset_x = dx;
        impl_->offset_y = dy;
    }
}

float Gfx::width() const
{
    return impl_ != nullptr ? impl_->width : 0.0f;
}

float Gfx::height() const
{
    return impl_ != nullptr ? impl_->height : 0.0f;
}

const ViewInfo &Gfx::view() const
{
    static const ViewInfo empty{};
    return impl_ != nullptr ? impl_->view : empty;
}

void Gfx::rect(float x, float y, float w, float h, Color color)
{
    if (impl_ == nullptr) {
        return;
    }
    DrawRectangleRec(
        Rectangle{x + impl_->offset_x, y + impl_->offset_y, w, h}, color);
}

void Gfx::rect_lines(float x, float y, float w, float h, float thickness, Color color)
{
    if (impl_ == nullptr) {
        return;
    }
    DrawRectangleLinesEx(
        Rectangle{x + impl_->offset_x, y + impl_->offset_y, w, h}, thickness, color);
}

void Gfx::rect_rotated(float center_x, float center_y, float width, float height, float angle,
                       Color color)
{
    if (impl_ == nullptr) {
        return;
    }
    const Rectangle rec{center_x + impl_->offset_x, center_y + impl_->offset_y, width, height};
    DrawRectanglePro(rec, Vector2{width * 0.5f, height * 0.5f}, angle * RAD2DEG, color);
}

void Gfx::circle(float center_x, float center_y, float radius, Color color)
{
    if (impl_ == nullptr) {
        return;
    }
    DrawCircleV(Vector2{center_x + impl_->offset_x, center_y + impl_->offset_y}, radius, color);
}

void Gfx::line(float x1, float y1, float x2, float y2, float thickness, Color color)
{
    if (impl_ == nullptr) {
        return;
    }
    DrawLineEx(Vector2{x1 + impl_->offset_x, y1 + impl_->offset_y},
               Vector2{x2 + impl_->offset_x, y2 + impl_->offset_y}, thickness, color);
}

void Gfx::texture(Texture2D tex, Rectangle source, Rectangle destination, Color tint)
{
    if (impl_ == nullptr) {
        return;
    }
    destination.x += impl_->offset_x;
    destination.y += impl_->offset_y;
    DrawTexturePro(tex, source, destination, Vector2{0.0f, 0.0f}, 0.0f, tint);
}

void Gfx::draw_target(const RenderTarget *target, float x, float y, float width, float height,
                      Color tint)
{
    if (impl_ == nullptr || target == nullptr || !target->valid()) {
        return;
    }
    const float w = width > 0.0f ? width : static_cast<float>(target->width);
    const float h = height > 0.0f ? height : static_cast<float>(target->height);
    const auto tex_width = static_cast<float>(target->handle.texture.width);
    const auto tex_height = static_cast<float>(target->handle.texture.height);
    DrawTexturePro(target->handle.texture,
                   Rectangle{0.0f, 0.0f, tex_width, -tex_height},
                   Rectangle{x + impl_->offset_x, y + impl_->offset_y, w, h},
                   Vector2{0.0f, 0.0f}, 0.0f, tint);
}

void Gfx::preload_text(std::string_view text, float scale, FontWeight weight)
{
    if (impl_ == nullptr || !impl_->ready) {
        return;
    }
    const float design_size = static_cast<float>(impl_->config.base_font_size) * scale;
    if (design_size > 0.0f) {
        impl_->fonts.preload(text, design_size, impl_->view.pixel_scale, weight);
    }
}

float Gfx::text_width(float scale, std::string_view label, FontWeight weight)
{
    if (impl_ == nullptr || !impl_->ready) {
        return 0.0f;
    }
    const float design_size = static_cast<float>(impl_->config.base_font_size) * scale;
    if (design_size <= 0.0f) {
        return 0.0f;
    }
    return impl_->fonts.text_width(label, design_size, impl_->view.pixel_scale, weight, 0.0f);
}

TextBounds Gfx::text_bounds(float scale, std::string_view label, FontWeight weight)
{
    if (impl_ == nullptr || !impl_->ready) {
        return {};
    }
    const float design_size = static_cast<float>(impl_->config.base_font_size) * scale;
    if (design_size <= 0.0f) {
        return {};
    }
    return impl_->fonts.text_bounds(label, design_size, impl_->view.pixel_scale, weight, 0.0f);
}

void Gfx::text(float x, float y, float scale, Color color, std::string_view label, FontWeight weight)
{
    text_ex(x, y, scale, 0.0f, color, label, weight);
}

void Gfx::text_ex(float x, float y, float scale, float spacing, Color color, std::string_view label,
                  FontWeight weight)
{
    if (impl_ == nullptr || !impl_->ready) {
        return;
    }
    const float design_size = static_cast<float>(impl_->config.base_font_size) * scale;
    if (design_size <= 0.0f) {
        return;
    }
    impl_->fonts.draw(label, design_size, impl_->view.pixel_scale, weight, spacing,
                      x + impl_->offset_x, y + impl_->offset_y, color);
}

void Gfx::text_centered(float center_x, float y, float scale, Color color, std::string_view label,
                        FontWeight weight)
{
    const float advance = text_width(scale, label, weight);
    text(center_x - advance * 0.5f, y, scale, color, label, weight);
}

void Gfx::text_right(float right_x, float y, float scale, Color color, std::string_view label,
                     FontWeight weight)
{
    const float advance = text_width(scale, label, weight);
    text(right_x - advance, y, scale, color, label, weight);
}

std::optional<int> Gfx::icon_codepoint(std::string_view name) const
{
    return impl_ != nullptr ? impl_->fonts.icon_codepoint(name) : std::nullopt;
}

bool Gfx::draw_icon(float x, float y, float size, Color color, std::string_view name,
                    FontWeight weight)
{
    if (impl_ == nullptr || !impl_->ready || size <= 0.0f) {
        return false;
    }
    const auto codepoint = impl_->fonts.icon_codepoint(name);
    if (!codepoint) {
        return false;
    }
    const std::string glyph = encode_codepoint(static_cast<unsigned int>(*codepoint));
    impl_->fonts.draw(glyph, size, impl_->view.pixel_scale, weight, 0.0f, x + impl_->offset_x,
                      y + impl_->offset_y, color);
    return true;
}

bool Gfx::screenshot(const char *path) const
{
    return export_screen(path);
}

} // namespace gizlet
