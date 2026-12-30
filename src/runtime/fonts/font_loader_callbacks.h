#pragma once

#include "core/assertion.h"
#include "core/image/image.h"
#include "runtime/texture_asset.h"

namespace FontLoader {

struct TextureUploadCallback {
    TextureAsset (*callback)(ImageData &, void *userdata) = nullptr;
    void *userdata = nullptr;

    TextureAsset operator()(ImageData &image) const {
        ASSERT(callback != nullptr);
        return this->callback(image, userdata);
    };
};

}; /* namespace FontLoader */
