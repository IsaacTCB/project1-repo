#pragma once

#include "core/image/image.h"
#include "core/math/vec2i.h"
#include "runtime/renderer/render_handles.h"
#include "runtime/renderer/stores/texture_store.h"

#include <cstdint>

struct TextureAsset {
private:
    TextureHandle m_handle{};
    PixelFormat m_format{};
    ITextureStore *m_store{};

public:
    operator TextureHandle() const { return m_handle; }

    /* WARN: the following is not thread safe. */
    [[nodiscard]] TextureHandle handle() const { return m_handle; }
    [[nodiscard]] PixelFormat format() const { return m_format; }
    [[nodiscard]] Vec2i size() const { return m_store->get_size(m_handle); };
    [[nodiscard]] int width() const { return this->size().x; };
    [[nodiscard]] int height() const { return this->size().y; };
    [[nodiscard]] uint64_t native() const { return m_store->get_native(m_handle); }
    [[nodiscard]] TextureFilterOverride filter() const { return m_store->get_filter(m_handle); }

    /* controls */
    void set_filter(TextureFilterOverride filter) { m_store->set_filter(m_handle, filter); }

    [[nodiscard]] bool valid() const { return m_handle.valid() && m_store; }
    [[nodiscard]] explicit operator bool() const { return this->valid(); }

    /* FOR INTERNAL USE ONLY!!! This function manually creates a TextureAsset object. */
    static TextureAsset create(TextureHandle handle, PixelFormat format, ITextureStore &store) {
        TextureAsset asset{};
        asset.m_handle = handle;
        asset.m_format = format;
        asset.m_store = &store;
        return asset;
    }
};
