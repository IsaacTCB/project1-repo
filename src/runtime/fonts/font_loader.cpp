#include "font_loader.h"

#include "runtime/fonts/decoders/font_bmfont.h"
#include "runtime/fonts/decoders/font_truetype.h"
#include "runtime/fonts/font_loader_callbacks.h"

#include <algorithm>
#include <filesystem>

namespace {

/* TODO: replace all font loader classes with pure functions instead. */

Bmf_FontLoader bmf(const FontLoader::TextureUploadCallback &texture_cb) {
    return Bmf_FontLoader(Bmf_FontLoader::LoadTextureCallback{
        .callback = [](ImageData &image, void *userdata) {
            const auto &upload = *static_cast<FontLoader::TextureUploadCallback *>(userdata);
            return upload(image);
        },
        .userdata = const_cast<FontLoader::TextureUploadCallback *>(&texture_cb),
    });
}

Ttf_FontLoader ttf(const FontLoader::TextureUploadCallback &texture_cb) {
    return Ttf_FontLoader(Ttf_FontLoader::LoadTextureCallback{
        .callback = [](std::vector<uint8_t> bitmap, int width, int height, void *userdata) {
            const auto &upload = *static_cast<FontLoader::TextureUploadCallback *>(userdata);

            /* HACK: renderer does not support grayscale images (yet!), so
             * convert 1 channel grayscale image into 4 channel rgba */
            std::vector<uint8_t> converted;
            converted.resize(width * height * 4);
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    const uint8_t coverage = bitmap[x + (y * width)];

                    uint8_t *dst = &converted[(x + (y * width)) * 4];
                    dst[2] = dst[1] = dst[0] = 0xFF;
                    dst[3] = coverage;
                }
            }

            ImageData image{
                .width = static_cast<size_t>(width),
                .height = static_cast<size_t>(height),
                .format = PixelFormat::RGBA8,
                .pixels = std::move(converted),
            };
            return upload(image);
        },
        .userdata = const_cast<FontLoader::TextureUploadCallback *>(&texture_cb),
    });
}

}; // namespace

bool FontLoader::is_bmfont(const std::filesystem::path &filepath) {
    auto ext = filepath.extension().generic_string();
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return ext == ".fnt" || ext == ".txt";
}

std::optional<FontResource> FontLoader::load(
    std::string_view path, std::vector<uint8_t> font_data,
    const TextureUploadCallback &texture_cb,
    const LoadDesc &opts) {
    /* HACK: detecting font type just from its extension is
     * not an optimal solution. I personally don't like it. But
     * raylib does it like this so it's prob fine... right? */
    if (is_bmfont(path)) {
        /* for bmfonts, pixel height is ignored */
        return bmf(texture_cb)
            .load(path,
                std::span{
                    font_data.data(),
                    font_data.data() + font_data.size(),
                });
    }

    /* load truetype font */
    return ttf(texture_cb)
        .load(std::move(font_data), opts);
}
