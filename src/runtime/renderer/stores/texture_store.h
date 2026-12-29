#pragma once

#include "core/image/image.h"
#include "core/math/vec2i.h"
#include "runtime/renderer/render_handles.h"

#include <cstdint>
#include <optional>

struct TextureInfo {
    /* TODO: add width, height, format, filtering, etc... */
    uint64_t native;
    // Vec2i size;
};

class ITextureStore {
public:
    virtual ~ITextureStore() = default;

    [[nodiscard]] virtual TextureHandle load(ImageData &image) = 0;
    virtual void destroy(TextureHandle texture) = 0;

    [[nodiscard]] virtual bool has(TextureHandle texture) const = 0;
    [[nodiscard]] virtual std::optional<TextureInfo> info(TextureHandle texture) const = 0;

    /* specific controls */
    [[nodiscard]] uint64_t get_native(TextureHandle texture) const {
        const auto info = this->info(texture);
        return info ? info->native : 0u;
    }

    // [[nodiscard]] Vec2i get_size(TextureHandle texture) const {
    //     const auto info = this->info(texture);
    //     return info ? info->size : Vec2i{};
    // }
};
