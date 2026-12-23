#pragma once

#include <cstdint>

/* extended charsets, printable ASCII is always included */
enum class FontCharset : uint32_t {
    None = 0,
    Latin1 = 1u << 0,         /* pt, es, fr, de, ... */
    LatinExtendedA = 1u << 1, /* pl, cs, tr, hu, ... */
    LatinExtendedB = 1u << 2,
    Greek = 1u << 3,
    Cyrillic = 1u << 4,
    Punctuation = 1u << 5, /* curly quotes, dashes, ellipsis */
    Currency = 1u << 6,    /* euro and other exotic currencies */

    ExtendedLatin = Latin1 | LatinExtendedA | LatinExtendedB,
};

/* bitwise OR overloader, allows to stack charsets like (Latin1 | LatinExtendedA), etc. */
constexpr FontCharset operator|(FontCharset a, FontCharset b) {
    return static_cast<FontCharset>(
        static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

/* returns true if the charset collection has a given charset flag */
constexpr bool has_charset(FontCharset set, FontCharset flag) {
    return (static_cast<uint32_t>(set) & static_cast<uint32_t>(flag)) != 0;
}
