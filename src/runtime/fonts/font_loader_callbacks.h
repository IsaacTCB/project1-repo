#pragma once

#include "core/assertion.h"
#include "core/image/image.h"
#include "runtime/renderer/render_handles.h"

namespace FontLoader {

struct TextureUploadCallback {
    TextureHandle (*callback)(ImageData &, void *userdata) = nullptr;
    void *userdata = nullptr;

    TextureHandle operator()(ImageData &image) const {
        ASSERT(callback != nullptr);
        return this->callback(image, userdata);
    };
};

}; /* namespace FontLoader */
