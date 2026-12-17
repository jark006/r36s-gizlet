#include "font_store.hpp"

#include "gizlet/env.hpp"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gizlet::detail {
namespace {

constexpr int kAtlasSize = 1024;
constexpr int kAtlasPadding = 1;
constexpr int kMaxPixelSize = 256;

std::uint32_t read_be32(const unsigned char *data)
{
    return (std::uint32_t{data[0]} << 24) | (std::uint32_t{data[1]} << 16) |
           (std::uint32_t{data[2]} << 8) | std::uint32_t{data[3]};
}

void write_be32(unsigned char *data, std::uint32_t value)
{
    data[0] = static_cast<unsigned char>((value >> 24) & 0xffu);
    data[1] = static_cast<unsigned char>((value >> 16) & 0xffu);
    data[2] = static_cast<unsigned char>((value >> 8) & 0xffu);
    data[3] = static_cast<unsigned char>(value & 0xffu);
}

// raylib 的 LoadFontData 只按偏移 0 调用 stbtt_InitFont，不支持 TTC 集合；
// 这里把集合中的第一个字体抽取为独立的 sfnt 数据。
std::vector<unsigned char> extract_ttc_face(const std::vector<unsigned char> &ttc)
{
    if (ttc.size() < 20 || std::memcmp(ttc.data(), "ttcf", 4) != 0) {
        return ttc;
    }
    const std::uint32_t faces = read_be32(ttc.data() + 8);
    if (faces == 0 || ttc.size() < 12 + 4 || read_be32(ttc.data() + 4) == 0) {
        return {};
    }
    const std::uint32_t face_offset = read_be32(ttc.data() + 12);
    if (face_offset > ttc.size() - 12) {
        return {};
    }
    const unsigned int table_count =
        (static_cast<unsigned int>(ttc[face_offset + 4]) << 8) | ttc[face_offset + 5];
    if (table_count == 0 || ttc.size() - face_offset - 12 < table_count * 16u) {
        return {};
    }
    struct TableRecord {
        const unsigned char *record;
        std::uint32_t offset;
        std::uint32_t length;
    };
    std::vector<TableRecord> tables;
    tables.reserve(table_count);
    std::size_t total = 12 + table_count * 16u;
    for (unsigned int i = 0; i < table_count; ++i) {
        const unsigned char *record = ttc.data() + face_offset + 12 + i * 16u;
        const std::uint32_t offset = read_be32(record + 8);
        const std::uint32_t length = read_be32(record + 12);
        if (offset > ttc.size() || length > ttc.size() - offset) {
            return {};
        }
        total += (length + 3u) & ~3u;
        tables.push_back(TableRecord{record, offset, length});
    }
    if (total > 64u * 1024u * 1024u) {
        return {};
    }
    std::vector<unsigned char> out(total, 0);
    std::memcpy(out.data(), ttc.data() + face_offset,
                std::min<std::size_t>(12, ttc.size() - face_offset));
    std::size_t data_offset = 12 + table_count * 16u;
    for (unsigned int i = 0; i < table_count; ++i) {
        unsigned char *record = out.data() + 12 + i * 16u;
        std::memcpy(record, tables[i].record, 8); // tag + checksum
        write_be32(record + 8, static_cast<std::uint32_t>(data_offset));
        write_be32(record + 12, tables[i].length);
        if (tables[i].length > 0) {
            std::memcpy(out.data() + data_offset, ttc.data() + tables[i].offset, tables[i].length);
        }
        data_offset += (tables[i].length + 3u) & ~3u;
    }
    return out;
}

std::vector<unsigned char> read_file_bytes(const std::string &path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return {};
    }
    file.seekg(0, std::ios::end);
    const auto size = file.tellg();
    if (size <= 0 || size > 64 * 1024 * 1024) {
        return {};
    }
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    file.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!file) {
        return {};
    }
    return extract_ttc_face(bytes);
}

std::string trim_newline(std::string value)
{
    while (!value.empty() &&
           (value.back() == '\n' || value.back() == '\r' || value.back() == ' ')) {
        value.pop_back();
    }
    return value;
}

std::string fc_match(const char *pattern)
{
    if (pattern == nullptr) {
        return {};
    }
    const std::string command = std::string{"fc-match -f '%{file}' '"} + pattern + "' 2>/dev/null";
    FILE *pipe = ::popen(command.c_str(), "r");
    if (pipe == nullptr) {
        return {};
    }
    char buffer[1024];
    const std::size_t size = std::fread(buffer, 1, sizeof(buffer) - 1, pipe);
    ::pclose(pipe);
    buffer[size] = '\0';
    std::string result = trim_newline(std::string{buffer});
    return file_exists(result) ? result : std::string{};
}

std::string first_existing(const std::vector<std::string> &candidates)
{
    for (const auto &candidate : candidates) {
        if (!candidate.empty() && file_exists(candidate)) {
            return candidate;
        }
    }
    return {};
}

std::string regular_from_dir(const char *dir, bool bold)
{
    if (dir == nullptr || *dir == '\0') {
        return {};
    }
    return (std::filesystem::path{dir} / (bold ? "GizletSans-Bold.ttf" : "GizletSans-Regular.ttf"))
        .string();
}

std::unordered_map<std::string, int> parse_icon_map(const std::string &text)
{
    std::unordered_map<std::string, int> result;
    std::size_t i = 0;
    const std::size_t n = text.size();
    const auto skip_ws = [&] {
        while (i < n && (text[i] == ' ' || text[i] == '\t' || text[i] == '\n' || text[i] == '\r')) {
            ++i;
        }
    };
    const auto parse_string = [&](std::string &out) -> bool {
        if (i >= n || text[i] != '"') {
            return false;
        }
        ++i;
        out.clear();
        while (i < n) {
            const char c = text[i++];
            if (c == '"') {
                return true;
            }
            if (c == '\\') {
                if (i >= n) {
                    return false;
                }
                const char escaped = text[i++];
                switch (escaped) {
                case 'n': out.push_back('\n'); break;
                case 't': out.push_back('\t'); break;
                case 'r': out.push_back('\r'); break;
                default: out.push_back(escaped); break;
                }
                continue;
            }
            out.push_back(c);
        }
        return false;
    };
    skip_ws();
    if (i >= n || text[i] != '{') {
        return result;
    }
    ++i;
    skip_ws();
    if (i < n && text[i] == '}') {
        return result;
    }
    while (i < n) {
        skip_ws();
        std::string key;
        if (!parse_string(key)) {
            break;
        }
        skip_ws();
        if (i >= n || text[i] != ':') {
            break;
        }
        ++i;
        skip_ws();
        int value = 0;
        bool negative = false;
        if (i < n && text[i] == '-') {
            negative = true;
            ++i;
        }
        bool digits = false;
        while (i < n && text[i] >= '0' && text[i] <= '9') {
            digits = true;
            value = value * 10 + (text[i] - '0');
            ++i;
        }
        if (!digits) {
            break;
        }
        result.emplace(std::move(key), negative ? -value : value);
        skip_ws();
        if (i < n && text[i] == ',') {
            ++i;
            continue;
        }
        break;
    }
    return result;
}

struct Face {
    std::string path;
    std::vector<unsigned char> bytes;
};

struct Glyph {
    int x{};
    int y{};
    int width{};
    int height{};
    int offset_x{};
    int offset_y{};
    int advance{};
    bool drawable{};
};

class Atlas {
public:
    Atlas(FontWeight weight_value, int pixel_size_value, const Face *face_value, bool nearest_value)
        : weight(weight_value), pixel_size(pixel_size_value), face(face_value), nearest(nearest_value)
    {
        recreate_texture();
    }

    ~Atlas()
    {
        if (texture.id != 0) {
            UnloadTexture(texture);
        }
    }

    Atlas(const Atlas &) = delete;
    Atlas &operator=(const Atlas &) = delete;

    bool valid() const { return texture.id != 0 && face != nullptr && !face->bytes.empty(); }

    void ensure(std::span<const int> requested)
    {
        if (!valid()) {
            return;
        }
        std::vector<int> missing;
        missing.reserve(requested.size() + 1);
        const auto add_missing = [&](int cp) {
            if (cp < 0 || cp == '\n' || cp == '\r' || cp == '\t') {
                return;
            }
            if (glyphs.find(cp) != glyphs.end()) {
                return;
            }
            if (std::find(missing.begin(), missing.end(), cp) == missing.end()) {
                missing.push_back(cp);
            }
        };
        add_missing('?');
        for (const int cp : requested) {
            add_missing(cp);
        }
        if (missing.empty()) {
            return;
        }

        // 估算最坏占用；空间不足时清空图集，下一帧会按需重新栅格化旧字符。
        const std::size_t worst = missing.size() *
            static_cast<std::size_t>((pixel_size + 2 * kAtlasPadding + 4) *
                                     (pixel_size + 2 * kAtlasPadding + 4));
        const std::size_t used = static_cast<std::size_t>(next_y) * kAtlasSize +
                                 static_cast<std::size_t>(next_x) * (pixel_size + 4);
        if (used + worst > static_cast<std::size_t>(kAtlasSize * kAtlasSize) ||
            (next_y > 0 && next_y * kAtlasSize > kAtlasSize * kAtlasSize / 4 &&
             worst > static_cast<std::size_t>(kAtlasSize * kAtlasSize) / 4)) {
            reset();
        }

        int glyph_count = 0;
        GlyphInfo *loaded = LoadFontData(face->bytes.data(), static_cast<int>(face->bytes.size()),
                                         pixel_size, missing.data(),
                                         static_cast<int>(missing.size()), FONT_DEFAULT,
                                         &glyph_count);
        if (loaded != nullptr && glyph_count > 0) {
            for (int i = 0; i < glyph_count; ++i) {
                const GlyphInfo &info = loaded[i];
                Glyph glyph{};
                glyph.advance = info.advanceX;
                glyph.offset_x = info.offsetX;
                glyph.offset_y = info.offsetY;
                const int cp = info.value;
                const bool whitespace = cp == 0x20 || cp == 0x09 || cp == 0x3000;
                const int width = info.image.width;
                const int height = info.image.height;
                if (!whitespace && width > 0 && height > 0 && info.image.data != nullptr) {
                    const int tile_w = width + 2 * kAtlasPadding;
                    const int tile_h = height + 2 * kAtlasPadding;
                    if (next_x + tile_w > kAtlasSize) {
                        next_x = 0;
                        next_y += std::max(row_height, 1);
                        row_height = 0;
                    }
                    if (tile_w <= kAtlasSize && next_y + tile_h <= kAtlasSize) {
                        std::vector<unsigned char> rgba(
                            static_cast<std::size_t>(tile_w) * tile_h * 4, 0);
                        const auto *coverage = static_cast<const unsigned char *>(info.image.data);
                        for (int row = 0; row < height; ++row) {
                            for (int column = 0; column < width; ++column) {
                                const std::size_t dst =
                                    (static_cast<std::size_t>(row + kAtlasPadding) * tile_w +
                                     (column + kAtlasPadding)) * 4;
                                rgba[dst + 0] = 255;
                                rgba[dst + 1] = 255;
                                rgba[dst + 2] = 255;
                                rgba[dst + 3] =
                                    coverage[static_cast<std::size_t>(row) * width + column];
                            }
                        }
                        UpdateTextureRec(texture,
                                         Rectangle{static_cast<float>(next_x),
                                                   static_cast<float>(next_y),
                                                   static_cast<float>(tile_w),
                                                   static_cast<float>(tile_h)},
                                         rgba.data());
                        glyph.x = next_x + kAtlasPadding;
                        glyph.y = next_y + kAtlasPadding;
                        glyph.width = width;
                        glyph.height = height;
                        glyph.drawable = true;
                        next_x += tile_w;
                        row_height = std::max(row_height, tile_h);
                    }
                }
                glyphs.insert_or_assign(cp, glyph);
            }
        }
        if (loaded != nullptr) {
            UnloadFontData(loaded, glyph_count);
        }
    }

    const Glyph *lookup(int codepoint) const
    {
        const auto found = glyphs.find(codepoint);
        if (found != glyphs.end()) {
            return &found->second;
        }
        const auto fallback = glyphs.find('?');
        return fallback != glyphs.end() ? &fallback->second : nullptr;
    }

    const FontWeight weight;
    const int pixel_size;
    const Face *face;
    const bool nearest;
    Texture2D texture{};

private:
    void recreate_texture()
    {
        if (texture.id != 0) {
            UnloadTexture(texture);
            texture = {};
        }
        Image blank = GenImageColor(kAtlasSize, kAtlasSize, BLANK);
        texture = LoadTextureFromImage(blank);
        UnloadImage(blank);
        if (texture.id != 0) {
            SetTextureFilter(texture, nearest ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(texture, TEXTURE_WRAP_CLAMP);
        }
    }

    void reset()
    {
        glyphs.clear();
        next_x = 0;
        next_y = 1;
        row_height = 0;
        recreate_texture();
    }

    std::unordered_map<int, Glyph> glyphs;
    int next_x{};
    int next_y{1};
    int row_height{};
};

} // namespace

FontPaths resolve_font_paths(const char *regular, const char *bold)
{
    FontPaths result;
    const auto try_explicit = [](const char *path) -> std::string {
        return path != nullptr && *path != '\0' && file_exists(path) ? std::string{path} : std::string{};
    };
    result.regular = try_explicit(regular);
    result.bold = try_explicit(bold);

    const char *font_dir = env_string("GIZLET_FONT_DIR");
    if (result.regular.empty()) {
        result.regular = first_existing({
            regular_from_dir(font_dir, false),
            try_explicit(env_string("GIZLET_FONT_PATH")),
            asset_path("assets/fonts/fallback.ttf"),
            asset_path("assets/fonts/GizletSans-Regular.ttf"),
            "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
            "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
            "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
            "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            fc_match("sans-serif:lang=zh-cn"),
            fc_match("sans-serif"),
        });
    }
    if (result.bold.empty()) {
        std::vector<std::string> candidates{
            regular_from_dir(font_dir, true),
            try_explicit(env_string("GIZLET_FONT_BOLD_PATH")),
            asset_path("assets/fonts/fallback-bold.ttf"),
            "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
            "/usr/share/fonts/noto-cjk/NotoSansCJK-Bold.ttc",
            fc_match("sans-serif:bold:lang=zh-cn"),
        };
        if (result.regular.ends_with("GizletSans-Regular.ttf")) {
            const std::filesystem::path swapped =
                std::filesystem::path{result.regular}.parent_path() / "GizletSans-Bold.ttf";
            candidates.insert(candidates.begin(), swapped.string());
        }
        result.bold = first_existing(candidates);
        if (result.bold.empty()) {
            result.bold = result.regular;
        }
    }
    if (result.bold.empty()) {
        result.bold = result.regular;
    }
    return result;
}

struct FontStore::Impl {
    Face regular;
    Face bold;
    std::unordered_map<std::string, int> icons;
    std::unordered_map<long long, std::unique_ptr<Atlas>> atlases;
    bool nearest{};
    bool ready{};

    const Face *face_for(FontWeight weight) const
    {
        if (weight == FontWeight::Bold && !bold.bytes.empty()) {
            return &bold;
        }
        return regular.bytes.empty() ? nullptr : &regular;
    }

    Atlas *atlas_for(FontWeight weight, float design_size, float pixel_scale)
    {
        const Face *face = face_for(weight);
        if (face == nullptr) {
            return nullptr;
        }
        const int physical = std::clamp(
            static_cast<int>(std::lround(design_size * pixel_scale)), 1, kMaxPixelSize);
        const long long key =
            static_cast<long long>(weight == FontWeight::Bold ? 1 : 0) * 100000 + physical;
        const auto found = atlases.find(key);
        if (found != atlases.end()) {
            return found->second.get();
        }
        auto atlas = std::make_unique<Atlas>(weight, physical, face, nearest);
        if (!atlas->valid()) {
            return nullptr;
        }
        auto *raw = atlas.get();
        atlases.emplace(key, std::move(atlas));
        return raw;
    }
};

FontStore::FontStore()
    : impl_(std::make_unique<Impl>())
{
}

FontStore::~FontStore()
{
    shutdown();
}

bool FontStore::init(const FontPaths &paths, const char *icon_map_path, bool nearest_filter)
{
    shutdown();
    impl_ = std::make_unique<Impl>();
    impl_->nearest = nearest_filter;
    impl_->regular.path = paths.regular;
    impl_->regular.bytes = read_file_bytes(paths.regular);
    if (impl_->regular.bytes.empty()) {
        std::fprintf(stderr, "gizlet: cannot load font: %s\n",
                     paths.regular.empty() ? "(none found)" : paths.regular.c_str());
        return false;
    }
    impl_->bold.path = paths.bold;
    impl_->bold.bytes = paths.bold == paths.regular ? impl_->regular.bytes : read_file_bytes(paths.bold);
    if (impl_->bold.bytes.empty()) {
        impl_->bold = impl_->regular;
    }

    std::string icon_path;
    if (icon_map_path != nullptr && *icon_map_path != '\0') {
        icon_path = icon_map_path;
    } else if (const char *dir = env_string("GIZLET_FONT_DIR")) {
        icon_path = (std::filesystem::path{dir} / "phosphor-icons.json").string();
    }
    if (icon_path.empty() || !file_exists(icon_path)) {
        const std::string local = asset_path("assets/fonts/phosphor-icons.json");
        if (file_exists(local)) {
            icon_path = local;
        }
    }
    if (file_exists(icon_path)) {
        std::ifstream file(icon_path, std::ios::binary);
        if (file) {
            const std::string text((std::istreambuf_iterator<char>(file)),
                                   std::istreambuf_iterator<char>());
            impl_->icons = parse_icon_map(text);
        }
    }
    impl_->ready = true;
    return true;
}

void FontStore::shutdown()
{
    if (impl_ == nullptr) {
        return;
    }
    impl_->atlases.clear();
    impl_->icons.clear();
    impl_->regular = {};
    impl_->bold = {};
    impl_->ready = false;
}

void FontStore::clear_atlases()
{
    if (impl_ != nullptr) {
        impl_->atlases.clear();
    }
}

std::optional<int> FontStore::icon_codepoint(std::string_view name) const
{
    if (impl_ == nullptr) {
        return std::nullopt;
    }
    const auto found = impl_->icons.find(std::string{name});
    if (found == impl_->icons.end()) {
        return std::nullopt;
    }
    return found->second;
}

namespace {

std::vector<int> codepoints_of(std::string_view text)
{
    std::vector<int> result;
    result.reserve(text.size());
    while (!text.empty()) {
        result.push_back(static_cast<int>(next_codepoint(text)));
    }
    return result;
}

} // namespace

void FontStore::preload(std::string_view text, float design_size, float pixel_scale,
                        FontWeight weight)
{
    if (impl_ == nullptr || !impl_->ready) {
        return;
    }
    Atlas *atlas = impl_->atlas_for(weight, design_size, pixel_scale);
    if (atlas == nullptr) {
        return;
    }
    const auto codepoints = codepoints_of(text);
    atlas->ensure(codepoints);
}

float FontStore::text_width(std::string_view text, float design_size, float pixel_scale,
                            FontWeight weight, float spacing)
{
    if (impl_ == nullptr || !impl_->ready || text.empty()) {
        return 0.0f;
    }
    Atlas *atlas = impl_->atlas_for(weight, design_size, pixel_scale);
    if (atlas == nullptr) {
        return 0.0f;
    }
    const auto codepoints = codepoints_of(text);
    atlas->ensure(codepoints);
    const float factor = design_size / static_cast<float>(atlas->pixel_size);
    const float space_advance = atlas->lookup(' ') != nullptr
        ? static_cast<float>(atlas->lookup(' ')->advance) * factor
        : design_size * 0.25f;
    float max_width = 0.0f;
    float line_width = 0.0f;
    bool first = true;
    for (const int cp : codepoints) {
        if (cp == '\n') {
            max_width = std::max(max_width, line_width);
            line_width = 0.0f;
            first = true;
            continue;
        }
        if (cp == '\t') {
            line_width += space_advance * 4.0f + spacing;
            first = false;
            continue;
        }
        const Glyph *glyph = atlas->lookup(cp);
        if (glyph == nullptr) {
            continue;
        }
        if (!first) {
            line_width += spacing;
        }
        line_width += static_cast<float>(glyph->advance) * factor;
        first = false;
    }
    return std::max(max_width, line_width);
}

TextBounds FontStore::text_bounds(std::string_view text, float design_size, float pixel_scale,
                              FontWeight weight, float spacing)
{
    TextBounds bounds{};
    if (impl_ == nullptr || !impl_->ready || text.empty()) {
        return bounds;
    }
    Atlas *atlas = impl_->atlas_for(weight, design_size, pixel_scale);
    if (atlas == nullptr) {
        return bounds;
    }
    const auto codepoints = codepoints_of(text);
    atlas->ensure(codepoints);
    const float factor = design_size / static_cast<float>(atlas->pixel_size);
    const Glyph *space = atlas->lookup(' ');
    const float space_advance =
        space != nullptr ? static_cast<float>(space->advance) * factor : design_size * 0.25f;
    const float line_step = design_size * 1.25f;
    bool any = false;
    float min_x = 0.0f;
    float min_y = 0.0f;
    float max_x = 0.0f;
    float max_y = 0.0f;
    float pen_x = 0.0f;
    float pen_y = 0.0f;
    bool first = true;
    for (const int cp : codepoints) {
        if (cp == '\n') {
            pen_x = 0.0f;
            pen_y += line_step;
            first = true;
            continue;
        }
        if (cp == '\t') {
            pen_x += space_advance * 4.0f;
            first = false;
            continue;
        }
        const Glyph *glyph = atlas->lookup(cp);
        if (glyph == nullptr) {
            continue;
        }
        if (!first) {
            pen_x += spacing;
        }
        if (glyph->drawable) {
            const float left = pen_x + static_cast<float>(glyph->offset_x) * factor;
            const float top = pen_y + static_cast<float>(glyph->offset_y) * factor;
            const float right = left + static_cast<float>(glyph->width) * factor;
            const float bottom = top + static_cast<float>(glyph->height) * factor;
            if (!any) {
                min_x = left;
                min_y = top;
                max_x = right;
                max_y = bottom;
                any = true;
            } else {
                min_x = std::min(min_x, left);
                min_y = std::min(min_y, top);
                max_x = std::max(max_x, right);
                max_y = std::max(max_y, bottom);
            }
        }
        pen_x += static_cast<float>(glyph->advance) * factor;
        first = false;
    }
    if (any) {
        bounds = TextBounds{min_x, min_y, max_x, max_y};
    }
    return bounds;
}

void FontStore::draw(std::string_view text, float design_size, float pixel_scale,
                     FontWeight weight, float spacing, float x, float y, Color color)
{
    if (impl_ == nullptr || !impl_->ready || text.empty()) {
        return;
    }
    Atlas *atlas = impl_->atlas_for(weight, design_size, pixel_scale);
    if (atlas == nullptr) {
        return;
    }
    const auto codepoints = codepoints_of(text);
    atlas->ensure(codepoints);
    const float factor = design_size / static_cast<float>(atlas->pixel_size);
    const Glyph *space = atlas->lookup(' ');
    const float space_advance =
        space != nullptr ? static_cast<float>(space->advance) * factor : design_size * 0.25f;
    const float line_step = design_size * 1.25f;
    float pen_x = x;
    const float origin_x = x;
    float pen_y = y;
    bool first = true;
    for (const int cp : codepoints) {
        if (cp == '\n') {
            pen_x = origin_x;
            pen_y += line_step;
            first = true;
            continue;
        }
        if (cp == '\t') {
            pen_x += space_advance * 4.0f;
            first = false;
            continue;
        }
        const Glyph *glyph = atlas->lookup(cp);
        if (glyph == nullptr) {
            continue;
        }
        if (!first) {
            pen_x += spacing;
        }
        if (glyph->drawable) {
            const float draw_x = pen_x + static_cast<float>(glyph->offset_x) * factor;
            const float draw_y = pen_y + static_cast<float>(glyph->offset_y) * factor;
            DrawTexturePro(atlas->texture,
                           Rectangle{static_cast<float>(glyph->x), static_cast<float>(glyph->y),
                                     static_cast<float>(glyph->width),
                                     static_cast<float>(glyph->height)},
                           Rectangle{draw_x, draw_y,
                                     static_cast<float>(glyph->width) * factor,
                                     static_cast<float>(glyph->height) * factor},
                           Vector2{0.0f, 0.0f}, 0.0f, color);
        }
        pen_x += static_cast<float>(glyph->advance) * factor;
        first = false;
    }
}

} // namespace gizlet::detail
