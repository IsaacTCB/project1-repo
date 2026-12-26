#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

#include "runtime/fonts/font_charset.h"
#include "runtime/fonts/font_loader_callbacks.h"
#include "runtime/fonts/font_resource.h"

namespace FontLoader {

struct LoadDesc {
    /* these are ignored by bmfont */
    uint32_t pixel_height = 16;
    uint8_t oversampling = 2;
    int atlas_width = 512;
    int atlas_height = 512;
    FontCharset charsets = FontCharset::None;
};

bool is_bmfont(const std::filesystem::path &filepath);

std::optional<FontResource> load(
    std::string_view path, std::vector<uint8_t> font_data,
    const TextureUploadCallback &texture_cb,
    const LoadDesc &opts = {});

}; // namespace FontLoader
