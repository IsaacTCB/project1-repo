#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "core/image/image.h"
#include "runtime/fonts/font_resource.h"
#include "runtime/renderer/render_handles.h"

struct BmFont;

struct Bmf_FontLoader {
public:
    struct LoadTextureFromImageCallback {
        using LoadTextureFn = TextureHandle (*)(ImageData &image, void *userdata);
        LoadTextureFn callback = nullptr;
        void *userdata = nullptr;
    };

public:
    explicit Bmf_FontLoader() = default;
    explicit Bmf_FontLoader(const LoadTextureFromImageCallback &texture_cb)
        : m_texture(texture_cb) {}

    void set_callbacks(const LoadTextureFromImageCallback &texture_cb) {
        m_texture = texture_cb;
    }

    std::optional<FontResource> load(std::string_view file_path, std::span<uint8_t> file_data);

private:
    bool bmfont_parse_text(BmFont &dst, std::span<uint8_t> data) const;
    std::optional<FontResource> bmfont_to_resource(BmFont &font, std::string_view file_path) const;

    LoadTextureFromImageCallback m_texture;
};
