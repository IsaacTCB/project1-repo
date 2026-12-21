#pragma once

#include <cstdint>
#include <vector>

#include "runtime/fonts/font_resource.h"
#include "runtime/renderer/render_handles.h"

namespace FontLoader {
struct LoadDesc;
};

struct Ttf_FontLoader {
public:
    struct LoadTextureCallback {
        using LoadTextureFn = TextureHandle (*)(std::vector<uint8_t> bitmap, int width, int height, void *userdata);
        LoadTextureFn callback = nullptr;
        void *userdata = nullptr;
    };

public:
    explicit Ttf_FontLoader() = default;
    explicit Ttf_FontLoader(const LoadTextureCallback &texture_load)
        : m_texture(texture_load) {}

    void set_callbacks(const LoadTextureCallback &callback) {
        m_texture = callback;
    }

    std::optional<FontResource> load_truetype(std::vector<uint8_t> file_data, const FontLoader::LoadDesc &opts);

private:
    LoadTextureCallback m_texture;
};
