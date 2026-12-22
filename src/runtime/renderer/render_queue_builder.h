#pragma once

#include "core/math/color.h"
#include "core/math/vec2.h"
#include "core/math/vec2i.h"

#include "render_handles.h"
#include "runtime/fonts/font_resource.h"
#include <string_view>

class RenderQueue;
class TextLayout;

/**
 * @class RenderQueueBuilder
 * @brief Populates a RenderQueue using high-level commands.
 */
class RenderQueueBuilder {
public:
    explicit RenderQueueBuilder(RenderQueue &queue)
        : m_queue(queue) {}

    /* ================ *
     *     Textures     *
     * ================ */
    void draw_texture_ex(TextureHandle texture, Color color, const Vec2i &position, const Vec2i &size, const Vec2 &anchor, float rotation);
    void draw_texture_uv_ex(TextureHandle texture, const Vec2 &uv_min, const Vec2 &uv_max, Color color, const Vec2i &position, const Vec2i &size, const Vec2 &anchor, float rotation);
    void draw_texture_uv(TextureHandle texture, const Vec2 &uv_min, const Vec2 &uv_max, const Vec2i &position, const Vec2i &size);
    void draw_texture_blended(TextureHandle texture, Color color, const Vec2i &position, const Vec2i &size);
    void draw_texture(TextureHandle texture, const Vec2i &position, const Vec2i &size);

    /* ================ *
     *   Solid Colors   *
     * ================ */
    void draw_color_ex(Color color, const Vec2i &position, const Vec2i &size, const Vec2 &anchor, float rotation);
    void draw_color(Color color, const Vec2i &position, const Vec2i &size);

    /* ================ *
     *  Text Rendering  *
     * ================ */
    /* TODO: replace FontResource with font handle */
    void draw_text_layout_ex(const TextLayout &layout, Color color, const Vec2i &position, const Vec2 &scale, const Vec2 &anchor, float rotation);
    void draw_text_layout(const TextLayout &layout, const Vec2i &position);
    void draw_text_ex(const FontResource &font, std::string_view string, Color color, const Vec2i &position, const Vec2 &scale, const Vec2 &anchor, float rotation);
    void draw_text(const FontResource &font, std::string_view string, const Vec2i &position);

public:
    /* FIXME: this function is only needed so that the renderer
     * can get its queue from a RenderContext object. */
    [[nodiscard]] const RenderQueue &queue() const { return m_queue; }

private:
    RenderQueue &m_queue;
};
