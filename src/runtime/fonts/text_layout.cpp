#include "text_layout.h"

#include "core/math/vec2.h"
#include "runtime/fonts/font_resource.h"

#include <algorithm>
#include <cmath>

namespace {

/* decodes the code point starting at string[i] and advances i past it. */
char32_t decode_utf8(std::string_view string, size_t &i) {
    constexpr char32_t REPLACEMENT_CHAR = 0xFFFD;

    const auto lead = static_cast<unsigned char>(string[i++]);
    if (lead < 0x80) {
        return lead;
    }

    int remaining = 0;
    char32_t code = 0;
    /* allowed range for the first continuation byte */
    unsigned char low = 0x80;
    unsigned char high = 0xBF;

    if (lead >= 0xC2 && lead <= 0xDF) {
        remaining = 1;
        code = lead & 0x1F;
    } else if (lead >= 0xE0 && lead <= 0xEF) {
        remaining = 2;
        code = lead & 0x0F;
        if (lead == 0xE0) {
            low = 0xA0; /* overlong */
        }
        if (lead == 0xED) {
            high = 0x9F; /* surrogates */
        }
    } else if (lead >= 0xF0 && lead <= 0xF4) {
        remaining = 3;
        code = lead & 0x07;
        if (lead == 0xF0) {
            low = 0x90; /* overlong */
        }
        if (lead == 0xF4) {
            high = 0x8F; /* above U+10FFFF */
        }
    } else {
        return REPLACEMENT_CHAR;
    }

    for (; remaining > 0; --remaining) {
        if (i >= string.size()) {
            return REPLACEMENT_CHAR;
        }
        const auto byte = static_cast<unsigned char>(string[i]);
        if (byte < low || byte > high) {
            return REPLACEMENT_CHAR;
        }
        code = (code << 6) | (byte & 0x3F);
        ++i;
        low = 0x80;
        high = 0xBF;
    }

    return code;
}

bool is_blank(char c) { return c == ' ' || c == '\t'; }
bool to_skip(char c) { return c == '\r'; }

const FontResource::Glyph *next_glyph(const FontResource &font, std::string_view string, size_t &i, char32_t &code) {
    code = decode_utf8(string, i);
    const auto *glyph = font.glyph(code);
    if (!glyph) {
        code = TextLayout::MISSING_CHAR;
        glyph = font.glyph(code);
    }
    return glyph;
}

/* where the cursor would end up after the word starting at i */
float word_end(const FontResource &font, std::string_view string, size_t i,
    char32_t previous, float x) {
    while (i < string.size() && !is_blank(string[i]) && string[i] != '\n') {
        if (to_skip(string[i])) {
            ++i;
            continue;
        }

        char32_t code = 0;
        const auto *glyph = next_glyph(font, string, i, code); /* advances i */
        if (!glyph) {
            continue;
        }

        if (previous != U'\0') {
            x += font.get_kerning(code, previous);
        }
        x += glyph->advance;
        previous = code;
    }
    return x;
}

template <typename GlyphFunc, typename LineFunc>
Vec2 walk_text(const FontResource &font, std::string_view string, GlyphFunc &&on_glyph, LineFunc &&on_line, float wrap_width) {
    const float ascent = font.metrics.ascent;
    const float height = ascent - font.metrics.descent;
    const float line_height = height + font.metrics.line_gap;

    const auto *space = font.glyph(U' ');
    const float tab_width = space ? space->advance * 4.0f : 0.0f;

    char32_t previous = U'\0';
    float cursor_x = 0.0f;
    float ink_end = 0.0f; /* end of the last non-blank glyph */
    float max_width = 0.0f;
    size_t line = 0;
    bool word_start = true;

    const auto end_line = [&] {
        const float baseline = std::floor(ascent + (static_cast<float>(line) * line_height));
        on_line(ink_end, baseline);
        max_width = std::max(max_width, ink_end);
    };
    const auto new_line = [&] {
        end_line();
        ++line;
        cursor_x = ink_end = 0.0f;
        previous = U'\0';
    };

    for (size_t i = 0; i < string.size();) {
        if (string[i] == '\n') {
            new_line();
            word_start = true;
            ++i;
            continue;
        }
        if (to_skip(string[i])) {
            ++i;
            continue;
        }
        if (string[i] == '\t') {
            if (tab_width > 0.0f) { /* jump to the next tab stop */
                cursor_x = (std::floor(cursor_x / tab_width) + 1.0f) * tab_width;
            }
            previous = U'\0';
            word_start = true;
            ++i;
            continue;
        }

        const bool blank = is_blank(string[i]);
        if (!blank && word_start && wrap_width > 0.0f && ink_end > 0.0f &&
            word_end(font, string, i, previous, cursor_x) > wrap_width) {
            new_line();
        }
        word_start = blank;

        char32_t code = 0;
        const auto *glyph = next_glyph(font, string, i, code); /* advances i */
        if (!glyph) {
            continue;
        }

        float kerning = previous != U'\0' ? font.get_kerning(code, previous) : 0.0f;

        /* a single word wider than the line gets split */
        if (!blank && wrap_width > 0.0f && ink_end > 0.0f &&
            cursor_x + kerning + glyph->advance > wrap_width) {
            new_line();
            kerning = 0.0f;
        }

        cursor_x += kerning;
        on_glyph(glyph, cursor_x);
        cursor_x += glyph->advance;
        previous = code;
        if (!blank) {
            ink_end = cursor_x;
        }
    }
    end_line(); /* last line */

    return Vec2{max_width, height + (static_cast<float>(line) * line_height)};
}

} // namespace

Vec2 TextLayout::measure(const FontResource &font, std::string_view string, const TextLayoutMeasureParams &params) {
    return walk_text(font, string, [](const auto *, float) {}, [](float, float) {}, params.wrap_width);
}

void TextLayout::extract_glyphs_from_string(const FontResource &font, std::string_view string, TextAlign align, float wrap_width) {
    m_lines.clear();
    m_glyphs.clear();
    m_glyphs.reserve(string.size());

    /* bind texture */
    m_atlas = font.atlas();

    size_t line_begin = 0;
    m_size = walk_text(
        font, string,
        [&](const auto *glyph, float x) { m_glyphs.emplace_back(glyph, x); },
        [&](float width, float baseline) {
            m_lines.push_back(Line{
                .begin = line_begin,
                .end = m_glyphs.size(),
                .width = width,
                .x_pos = 0.0f,
                .y_pos = baseline,
            });
            line_begin = m_glyphs.size();
        },
        wrap_width);

    const auto get_offset_x = [](float box_width, float src_width, TextAlign align) -> float {
        switch (align) {
            case TextAlign::LEFT:
            default:
                return 0.0f;
            case TextAlign::CENTER:
                return std::floor((box_width - src_width) * 0.5f);
            case TextAlign::RIGHT:
                return box_width - src_width;
        }
    };

    for (auto &line : m_lines) {
        line.x_pos = get_offset_x(m_size.x, line.width, align);
    }
}

void TextLayout::build_glyph_quads() {
    m_quads.clear();
    m_quads.reserve(m_glyphs.size());

    for (const auto &line : m_lines) {
        for (size_t i = line.begin; i < line.end; ++i) {
            const auto *glyph = m_glyphs[i].glyph;
            if (glyph->size.x >= 1.0f && glyph->size.y >= 1.0f) {
                Vec2 pos = Vec2{m_glyphs[i].x_pos, 0.0f};
                pos += Vec2{line.x_pos, line.y_pos};

                m_quads.emplace_back(GlyphQuad{
                    .uv_min = glyph->uv_min,
                    .uv_max = glyph->uv_max,
                    .position = pos + glyph->bearing,
                    .size = glyph->size,
                });
            }
        }
    }
}
