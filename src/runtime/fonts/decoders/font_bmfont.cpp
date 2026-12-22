#include <filesystem>
#include <string_view>

#include "core/assertion.h"
#include "core/logger.h"
#include "core/math/vec2.h"
#include "core/math/vec2i.h"
#include "runtime/fonts/decoders/font_bmfont.h"
#include "runtime/fonts/font_resource.h"
#include "runtime/image/decoder.h"

/* namespace aliases */
namespace fs = std::filesystem;

/* intermediate font structure in which bmfont parsers write
 * to, which is then converted into FontResource object. */
struct BmFont {
public:
    struct Kerning {
        char32_t first, second;
        int amount;
    };

    struct Glyph {
        char32_t unicode;

        int src_x;
        int src_y;
        int src_width;
        int src_height;

        int xoffset;
        int yoffset;
        int xadvance;

        int page, channel;
    };

public:
    int line_height, base;
    int scale_width, scale_height;

    std::vector<std::string> pages;
    std::vector<Glyph> glyphs;
    std::vector<Kerning> kerning;

    operator bool() const {
        return this->scale_width > 0 &&
               this->scale_height > 0 &&
               this->line_height > 0;
    }
};

std::optional<FontResource> Bmf_FontLoader::load(std::string_view file_path, std::span<uint8_t> file_data) const {
    BmFont font{};

    /* TODO: add support for the others descriptor formats (e.g. binary, and possibly xml) */
    if (!bmfont_parse_text(font, file_data)) {
        LOG_ERROR("failed to parse bmfont descriptor file (TEXT mode) at '{}'", file_path);
        return std::nullopt;
    }

    return bmfont_to_resource(font, file_path);
}

namespace {

constexpr std::string_view next_line(std::string_view &text) {
    auto pos = text.find('\n');
    std::string_view line = text.substr(0, pos);
    if (!line.empty() && line.back() == '\r') { /* stupid CRLF */
        line.remove_suffix(1);
    }
    text.remove_prefix(pos == std::string_view::npos ? text.size() : pos + 1);
    return line;
}

constexpr int parse_int_field(std::string_view line, std::string_view key) {
    int value = 0;
    auto pos = line.find(key);
    if (pos != std::string_view::npos) {
        line.remove_prefix(pos + key.size());
        std::from_chars(line.data(), line.data() + line.size(), value);
    }
    return value;
}

constexpr std::string_view parse_str_field(std::string_view line, std::string_view key) {
    auto pos = line.find(key);
    if (pos == std::string_view::npos) {
        return {};
    }
    line.remove_prefix(pos + key.size());

    if (!line.empty() && line.front() == '"') {
        line.remove_prefix(1); /* skip opening quote */
        auto end = line.find('"');
        return line.substr(0, end);
    }

    auto end = line.find_first_of(" \t\r\n");
    return line.substr(0, end);
}

} // namespace

/* Parses text file bmfont descriptors. This parser is probably not safe. */
bool Bmf_FontLoader::bmfont_parse_text(BmFont &dst, std::span<uint8_t> data) const {
    BmFont font;

    std::string_view file_text{
        reinterpret_cast<char *>(data.data()),
        reinterpret_cast<char *>(data.data()) + data.size()};

    auto line = next_line(file_text); /* first line is skipped */
    if (!line.starts_with("info ")) {
        return false;
    }

    line = next_line(file_text);
    if (!line.starts_with("common ")) {
        return false;
    }

    font.line_height = parse_int_field(line, "lineHeight=");
    font.base = parse_int_field(line, "base=");
    font.scale_width = parse_int_field(line, "scaleW=");
    font.scale_height = parse_int_field(line, "scaleH=");

    int pages = parse_int_field(line, "pages=");
    if (pages > 0) {
        std::vector<std::string> paths;
        paths.reserve(pages);

        /* read pages group */
        for (int i = 0; i < pages; ++i) {
            line = next_line(file_text);
            if (!line.starts_with("page ")) {
                return false;
            }

            auto page_path = parse_str_field(line, "file=");
            if (page_path.empty()) {
                return {};
            }
            paths.emplace_back(page_path);
        }
        font.pages = std::move(paths);
    }

    /* start of chars group */
    line = next_line(file_text);
    if (!line.starts_with("chars ")) {
        return false;
    }
    {
        int char_count = parse_int_field(line, "count=");
        if (char_count <= 0) {
            return false;
        }

        std::vector<BmFont::Glyph> glyphs;
        glyphs.reserve(char_count);
        for (int i = 0; i < char_count; ++i) {
            line = next_line(file_text);
            if (!line.starts_with("char ")) {
                /* EOF reached, this file is malformed */
                return false;
            }

            glyphs.emplace_back(BmFont::Glyph{
                .unicode = static_cast<char32_t>(parse_int_field(line, "id=")),

                .src_x = parse_int_field(line, "x="),
                .src_y = parse_int_field(line, "y="),
                .src_width = parse_int_field(line, "width="),
                .src_height = parse_int_field(line, "height="),

                .xoffset = parse_int_field(line, "xoffset="),
                .yoffset = parse_int_field(line, "yoffset="),
                .xadvance = parse_int_field(line, "xadvance="),

                .page = parse_int_field(line, "page="),
                .channel = parse_int_field(line, "chnl="),
            });
        }
        font.glyphs = std::move(glyphs);
    }

    /* kerning group (optional) */
    line = next_line(file_text);
    if (line.starts_with("kernings ")) {
        int kern_count = parse_int_field(line, "count=");

        std::vector<BmFont::Kerning> kerning;
        kerning.reserve(kern_count);

        /* iterate through kerning table */
        for (int i = 0; i < kern_count; ++i) {
            line = next_line(file_text);
            if (!line.starts_with("kerning ")) {
                /* EOF reached, this file is malformed */
                return false;
            }
            kerning.emplace_back(BmFont::Kerning{
                .first = static_cast<char32_t>(parse_int_field(line, "first=")),
                .second = static_cast<char32_t>(parse_int_field(line, "second=")),
                .amount = parse_int_field(line, "amount="),
            });
        }

        font.kerning = std::move(kerning);
    }

    dst = std::move(font);
    return true;
}

std::optional<FontResource> Bmf_FontLoader::bmfont_to_resource(BmFont &font, std::string_view file_path) const {
    ASSERT(font);

    FontResource result{};

    /* 1. calculate font metrics */
    result.metrics = {
        .ascent = static_cast<float>(font.base),
        .descent = static_cast<float>(font.base - font.line_height),
        .line_gap = 0.0f,
    };

    /* 2. convert glyphs and map UV coords */
    const Vec2 atlas_size = Vec2{
        static_cast<float>(font.scale_width),
        static_cast<float>(font.scale_height),
    };
    for (const auto &glyph : font.glyphs) {
        const Vec2i glyph_offset{glyph.src_x, glyph.src_y};
        const Vec2i glyph_size{glyph.src_width, glyph.src_height};
        result.add_glyph(glyph.unicode,
            FontResource::Glyph{
                .uv_min = Vec2{glyph_offset} / atlas_size,
                .uv_max = Vec2{glyph_offset + glyph_size} / atlas_size,
                .size = Vec2{glyph_size},
                .bearing = Vec2{
                    static_cast<float>(glyph.xoffset),
                    static_cast<float>(glyph.yoffset - font.base),
                },
                .advance = static_cast<float>(glyph.xadvance),
            });
    }

    /* 3. apply kerning table */
    for (const auto &kern : font.kerning) {
        result.set_kerning(
            kern.second, kern.first, /* takes current, then previous. */
            static_cast<float>(kern.amount));
    }

    /* 4. load image file, then submit it as a texture */
    ASSERT(font.pages.size() == 1, "bmfont must have exactly 1 texture page");
    const auto image_path = fs::path{file_path}.replace_filename(font.pages[0]);
    if (!fs::exists(image_path) || !fs::is_regular_file(image_path)) {
        return std::nullopt;
    }
    ImageData image = Image::decode(image_path.generic_string());
    if (!image) {
        LOG_ERROR("failed to load image (TEXT mode) at '{}'", image_path.generic_string());
        return std::nullopt;
    }

    result.set_atlas(m_texture.callback(image, m_texture.userdata));
    ASSERT(result.atlas(), "failed to upload atlas texture to renderer");

    return result;
}
