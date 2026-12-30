#pragma once

#include "core/image/image.h"
#include "core/math/vec2i.h"
#include "runtime/renderer/render_handles.h"

#include <cstdint>
#include <optional>

enum class TextureFilterOverride : uint8_t {
    DISABLED, /* uses global setting */
    NEAREST,
    LINEAR,
};

struct TextureInfo {
    /* TODO: add width, height, format, filtering, etc... */
    uint64_t native;
    TextureFilterOverride filter;
    PixelFormat format;
    Vec2i size;
};

/* WARN: this whole class is main thread only. */
class ITextureStore {
public:
    virtual ~ITextureStore() = default;

    [[nodiscard]] virtual TextureHandle load(ImageData &image) = 0;
    virtual void destroy(TextureHandle texture) = 0;

    [[nodiscard]] virtual bool has(TextureHandle texture) const = 0;
    [[nodiscard]] virtual std::optional<TextureInfo> info(TextureHandle texture) const = 0;

    /* specific controls */
    [[nodiscard]] PixelFormat get_format(TextureHandle texture) const {
        const auto info = this->info(texture);
        return info ? info->format : PixelFormat::INVALID;
    }

    [[nodiscard]] Vec2i get_size(TextureHandle texture) const {
        const auto info = this->info(texture);
        return info ? info->size : Vec2i{};
    }

    [[nodiscard]] uint64_t get_native(TextureHandle texture) const {
        const auto info = this->info(texture);
        return info ? info->native : 0u;
    }

    /**
     * @brief Override sampler filtering on a per-texture basis.
     *
     * For changing global filter state, check set_global_filter().
     *
     * @param texture Valid texture.
     * @param filter Filter override mode.
     */
    virtual void set_filter(TextureHandle texture, TextureFilterOverride filter) = 0;

    /**
     * @brief Returns the current override for a specific texture.
     *
     * This is not the effective filter state! If the texture has no override set,
     * this function should return TextureFilterOverride::DISABLED.
     *
     * @param texture Valid texture.
     * @return Per-texture sampler filter states. One of ::TextureFilterOverride,
     * DISABLED if texture is invalid.
     */
    [[nodiscard]] TextureFilterOverride get_filter(TextureHandle texture) const {
        const auto info = this->info(texture);
        return info ? info->filter : TextureFilterOverride::DISABLED;
    }

    /**
     * @brief Updates the default global texture sampler filtering.
     * @param filter One of ::TextureFilterOverride. Passing DISABLED defaults to LINEAR.
     */
    virtual void set_global_filter(TextureFilterOverride filter) = 0;

    /**
     * @brief Returns the current global texture sampler filtering state.
     * @return One of ::TextureFilterOverride.
     */
    [[nodiscard]] virtual TextureFilterOverride get_global_filter() const = 0;
};
