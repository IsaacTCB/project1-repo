#pragma once

#include "core/assertion.h"
#include "core/image/image.h"
#include "core/math/vec2i.h"
#include "runtime/renderer/render_handles.h"
#include "runtime/renderer/stores/texture_store.h"

#include <cstdint>

struct TextureAsset {
private:
    TextureHandle m_handle{};
    ITextureStore *m_store{};

    [[nodiscard]] bool assert_valid() const {
        const bool is_valid = valid();
        ASSERT(is_valid, "Attempted to write to an invalid TextureAsset!");
        return is_valid;
    }

public:
    operator TextureHandle() const {
        return handle();
    }

    /* ================================================= */
    /* WARN: the following commands are not thread safe. */
    /* ================================================= */

    [[nodiscard]] TextureHandle handle() const {
        return valid() ? m_handle : TextureHandle{};
    }

    [[nodiscard]] PixelFormat format() const {
        return valid() ? m_store->get_format(m_handle) : PixelFormat{};
    }

    [[nodiscard]] Vec2i size() const {
        return valid() ? m_store->get_size(m_handle) : Vec2i{};
    }

    [[nodiscard]] int width() const {
        return size().x;
    }

    [[nodiscard]] int height() const {
        return size().y;
    }

    [[nodiscard]] uint64_t native() const {
        return valid() ? m_store->get_native(m_handle) : 0;
    }

    [[nodiscard]] TextureFilterOverride filter() const {
        return valid() ? m_store->get_filter(m_handle) : TextureFilterOverride{};
    }

    /* controls */
    void set_filter(TextureFilterOverride filter) {
        if (!assert_valid()) {
            return;
        }
        m_store->set_filter(m_handle, filter);
    }

    [[nodiscard]] bool valid() const {
        return m_handle.valid() && m_store;
    }

    [[nodiscard]] explicit operator bool() const {
        return valid();
    }

    /* FOR INTERNAL USE ONLY!!! */
    static TextureAsset create(TextureHandle handle, ITextureStore &store) {
        TextureAsset asset{};
        asset.m_handle = handle;
        asset.m_store = &store;
        return asset;
    }
};
