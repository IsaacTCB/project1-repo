#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "core/image/image.h"
#include "runtime/fonts/font_resource.h"
#include "runtime/renderer/stores/texture_store.h"

#include "asset_ref.h"
#include "texture_asset.h"

/* TODO: move these ref declarations outta here */
class TextureRef : public AssetRefMixin<TextureRef, TextureAsset> {
public:
    using AssetRefMixin::AssetRefMixin;

    /* misc */
    [[nodiscard]] bool valid() const { return static_cast<bool>(this->get()); }
    [[nodiscard]] explicit operator bool() const { return this->valid(); }
};

class FontRef : public AssetRefMixin<FontRef, FontResource> {
public:
    using AssetRefMixin::AssetRefMixin;
    [[nodiscard]] const FontResource &resource() const { return *this->get(); }

    /* misc */
    [[nodiscard]] bool valid() const { return static_cast<bool>(this->get()); }
    [[nodiscard]] explicit operator bool() const { return this->valid(); }
};

class ImageData;
class AssetService {
public:
    class Provider {
    public:
        ITextureStore *texture = nullptr;
    };

public:
    explicit AssetService();
    explicit AssetService(const ::AssetService::Provider &provider);
    ~AssetService();

    /* TODO: implement functionality for this. */
    void clear();

    TextureRef get_texture(std::string_view path);
    TextureRef create_texture(ImageData &image);

    FontRef get_font(std::string_view path, uint32_t pixel_height);

private:
    [[nodiscard]] TextureAsset load_texture(std::string_view path) const;
    void unload_texture(const TextureAsset &texture) const;
    FontResource load_font(std::string_view path, uint32_t pixel_height);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
    const Provider m_provider;
};
