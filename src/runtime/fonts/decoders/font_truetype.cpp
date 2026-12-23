#include "font_truetype.h"

#include "core/assertion.h"
#include "core/math/vec2i.h"
#include "runtime/fonts/font_charset.h"
#include "runtime/fonts/font_loader.h"
#include "runtime/fonts/font_resource.h"

#include <climits>
#include <cstdint>
#include <optional>
#include <vector>

#include <stb_truetype.h>

namespace {

struct CharsetRange {
    FontCharset flag;
    int first;
    int last; /* inclusive */
};

/* unicode charset ranges, must not overlap */
constexpr CharsetRange CHARSET_RANGES[] = {
    {.flag = FontCharset::Latin1, .first = 0x00A0, .last = 0x00FF},
    {.flag = FontCharset::LatinExtendedA, .first = 0x0100, .last = 0x017F},
    {.flag = FontCharset::LatinExtendedB, .first = 0x0180, .last = 0x024F},
    {.flag = FontCharset::Greek, .first = 0x0370, .last = 0x03FF},
    {.flag = FontCharset::Cyrillic, .first = 0x0400, .last = 0x04FF},
    {.flag = FontCharset::Punctuation, .first = 0x2010, .last = 0x205E},
    {.flag = FontCharset::Currency, .first = 0x20A0, .last = 0x20C0},
};

std::vector<int> collect_codepoints(const stbtt_fontinfo &info, FontCharset charsets) {
    constexpr int ASCII_FIRST_CHAR = 32;
    constexpr int ASCII_CHAR_COUNT = 95;

    std::vector<int> codepoints;

    /* ASCII is unconditional, always present */
    codepoints.reserve(ASCII_CHAR_COUNT);
    for (int i = 0; i < static_cast<int>(ASCII_CHAR_COUNT); ++i) {
        codepoints.push_back(static_cast<int>(ASCII_FIRST_CHAR) + i);
    }

    /* load extended charsets, if enabled */
    for (const auto &range : CHARSET_RANGES) {
        if (!has_charset(charsets, range.flag)) {
            continue;
        }
        for (int cp = range.first; cp <= range.last; ++cp) {
            /* skip what the font lacks, so it wastes no atlas space */
            if (stbtt_FindGlyphIndex(&info, cp) != 0) {
                codepoints.push_back(cp);
            }
        }
    }

    return codepoints;
}

} // namespace

std::optional<FontResource> Ttf_FontLoader::load(std::vector<uint8_t> file_data, const FontLoader::LoadDesc &opts) const {
    ASSERT(m_texture.callback, "FontLoader callbacks was not setup");

    if (opts.pixel_height >= INT_MAX) {
        /* font size is bigger than the signed int max
         * (which stb_truetype uses internally) */
        ASSERT(false, "font size is bigger than the signed int max value");
        return {};
    }

    stbtt_fontinfo info{};
    if (!stbtt_InitFont(&info, file_data.data(), 0)) {
        return std::nullopt;
    }

    std::vector<int> codepoints = collect_codepoints(info, opts.charsets);
    const int count = static_cast<int>(codepoints.size());

    /* 1. generate glyph atlas image */
    std::vector<uint8_t> pixels(
        opts.atlas_width * opts.atlas_height, 0);

    stbtt_pack_context pack{};
    if (!stbtt_PackBegin(
            &pack, pixels.data(),
            opts.atlas_width, opts.atlas_height,
            0, 2, nullptr)) {
        return std::nullopt;
    }

    stbtt_PackSetOversampling(&pack, opts.oversampling, opts.oversampling);

    std::vector<stbtt_packedchar> packed(codepoints.size());

    stbtt_pack_range range{};
    range.font_size = static_cast<float>(opts.pixel_height);
    range.array_of_unicode_codepoints = codepoints.data();
    range.num_chars = count;
    range.chardata_for_range = packed.data();

    const int packed_ok = stbtt_PackFontRanges(&pack, file_data.data(), 0, &range, 1);
    stbtt_PackEnd(&pack);
    if (!packed_ok) {
        /* usually means the atlas is too small for the chosen charsets */
        return std::nullopt;
    }

    FontResource result;

    /* 2. calculate metrics from text info */
    int ascent, descent, line_gap;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &line_gap);
    const float scale = stbtt_ScaleForPixelHeight(&info, static_cast<float>(opts.pixel_height));
    result.metrics = {
        .ascent = static_cast<float>(ascent) * scale,
        .descent = static_cast<float>(descent) * scale,
        .line_gap = static_cast<float>(line_gap) * scale,
    };

    /* 3. convert stbtt glyphs into proper Glyphs */
    const Vec2 atlas_size = Vec2{
        static_cast<float>(opts.atlas_width),
        static_cast<float>(opts.atlas_height),
    };

    /* look up glyph indices once */
    std::vector<int> glyph_indices(codepoints.size());
    for (int i = 0; i < count; ++i) {
        glyph_indices[i] = stbtt_FindGlyphIndex(&info, codepoints[i]);
    }

    for (int i = 0; i < count; ++i) {
        const auto &g = packed[i];
        const FontResource::Glyph glyph{
            .uv_min =
                Vec2{static_cast<float>(g.x0), static_cast<float>(g.y0)} / atlas_size,
            .uv_max =
                Vec2{static_cast<float>(g.x1), static_cast<float>(g.y1)} / atlas_size,

            .size = Vec2{
                g.xoff2 - g.xoff,
                g.yoff2 - g.yoff,
            },
            .bearing = Vec2{
                g.xoff,
                g.yoff,
            },
            .advance = g.xadvance,
        };
        const auto previous = static_cast<FontResource::Codepoint>(codepoints[i]);
        result.add_glyph(previous, glyph);

        /* get kerning values */
        for (int j = 0; j < count; ++j) {
            const int kern = stbtt_GetGlyphKernAdvance(&info, glyph_indices[i], glyph_indices[j]);
            if (kern == 0) {
                continue;
            }
            result.set_kerning(
                static_cast<FontResource::Codepoint>(codepoints[j]),
                previous,
                static_cast<float>(kern) * scale);
        }
    }

    /* 4. submit atlas glyph to gpu (temporary) */
    result.set_atlas(m_texture.callback(
        std::move(pixels),
        static_cast<int>(opts.atlas_width),
        static_cast<int>(opts.atlas_height),
        m_texture.userdata));
    if (!result.valid()) {
        return std::nullopt;
    }

    return result;
}
