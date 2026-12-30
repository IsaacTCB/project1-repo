#include "renderer_2d.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <variant>

#include "core/assertion.h"
#include "core/image/image.h"
#include "core/logger.h"
#include "core/math/base.h"
#include "core/math/vec2.h"
#include "core/math/vec2i.h"
#include "core/view_context_2d.h"
#include "graphics/api/render_device.h"
#include "graphics/api/render_device_factory.h"
#include "runtime/renderer/batch_builder_2d.h"
#include "runtime/renderer/render_handles.h"
#include "runtime/renderer/render_queue.h"
#include "runtime/renderer/stores/texture_store.h"

#define ASSERT_DEVICE_READY() \
    ASSERT(m_rd, "Renderer: Called renderer method without having render device initialized with 'build_device()'")

bool Renderer2D::attach_device(std::unique_ptr<IRenderDeviceFactory> factory) {
    m_rd = (*factory)();
    return m_rd != nullptr;
}

void Renderer2D::init() {
    ASSERT_DEVICE_READY();
    init_device();
}

/* ==================== *
 *   Texture controls  *
 * ==================== */

class Renderer2D::TextureStore final : public ITextureStore {
public:
    explicit TextureStore(IRenderDevice *rd)
        : m_rd(rd) {}

    [[nodiscard]] TextureHandle load(ImageData &image) override {
        /* TODO: use a stable pointer instead */
        const auto texture = m_rd->load_texture(image);
        if (texture) {
            auto *f = resolve(texture);
            f->opts.size = Vec2i{
                static_cast<int>(image.width),
                static_cast<int>(image.height),
            };
            f->opts.format = image.format;
        }
        return texture;
    }

    void destroy(TextureHandle texture) override {
        m_rd->destroy_texture(texture);
        if (auto *r = find(texture)) {
            r->alive = false;
        }
    }

    [[nodiscard]] bool has(TextureHandle texture) const override {
        return m_rd->has_texture(texture);
    }

    [[nodiscard]]
    std::optional<TextureInfo> info(TextureHandle texture) const override {
        const auto info = m_rd->get_texture_info(texture);
        if (!info) {
            return std::nullopt;
        }
        if (const Record *r = find(texture)) {
            return TextureInfo{
                .native = info->native_handle,
                .filter = r->opts.filter,
                .format = r->opts.format,
                .size = r->opts.size,
            };
        }
        return std::nullopt;
    }

    void set_filter(TextureHandle texture, TextureFilterOverride filter) override {
        if (Record *r = resolve(texture)) {
            r->opts.filter = filter;
        }
    }

    void set_global_filter(TextureFilterOverride filter) override {
        m_global_filter = filter != TextureFilterOverride::NEAREST;
    }

    [[nodiscard]] TextureFilterOverride get_global_filter() const override {
        return m_global_filter ? TextureFilterOverride::LINEAR : TextureFilterOverride::NEAREST;
    }

private:
    struct Record {
        size_t generation = 0;
        bool alive = false;
        struct RecordOpts {
            Vec2i size;
            TextureFilterOverride filter = TextureFilterOverride::DISABLED;
            PixelFormat format = PixelFormat::INVALID;
        } opts{};
    };

    Record *resolve(TextureHandle texture) {
        if (!texture || !m_rd->has_texture(texture)) {
            return nullptr;
        }

        const auto needed_max = texture.index() + 1;
        if (needed_max > m_records.size()) {
            m_records.resize(needed_max);
        }

        auto &r = m_records[texture.index()];
        if (!r.alive || r.generation != texture.gen()) {
            r = Record{.generation = texture.gen(), .alive = true, .opts{}};
        }
        return &r;
    }

    [[nodiscard]] const Record *find(TextureHandle texture) const {
        const auto idx = texture.index();
        if (!texture || idx >= m_records.size()) {
            return nullptr;
        }
        const auto &r = m_records[idx];
        return r.alive && r.generation == texture.gen() ? &r : nullptr;
    }

    [[nodiscard]] Record *find(TextureHandle texture) {
        const auto *const_this = const_cast<const TextureStore *>(this);
        return const_cast<Record *>(const_this->find(texture));
    }

    std::vector<Record> m_records;
    bool m_global_filter = false; /* global filter */
    IRenderDevice *m_rd;
};

[[nodiscard]] const ITextureStore &Renderer2D::texture() const {
    ASSERT(m_textures);
    return *m_textures;
}

[[nodiscard]] ITextureStore &Renderer2D::texture() {
    ASSERT(m_textures);
    return *m_textures;
}

/* ================== *
 *  Frame rendering   *
 * ================== */

template <class... Ts>
struct Overload : Ts... {
    using Ts::operator()...;
};

void Renderer2D::update_view_projection(const ViewContext2D &view) {
    /* update projection */
    auto ortho = view.get_ortho();
    m_rd->matrix_ortho(m_matrices.projection,
        ortho.tl.x, ortho.br.x, ortho.br.y, ortho.tl.y, -1.0f, 1.0f);

    /* update view matrix */
    m_rd->matrix_translate_rotate_scale(m_matrices.view,
        /* position */
        {view.view_camera->position.x, view.view_camera->position.y, 0.0f},

        /* rotation */
        view.view_camera->rotation,
        {0.0f, 0.0f, 1.0f},

        /* scale */
        {1.0f, 1.0f, 1.0f},

        /* offset */
        {view.view_camera->offset.x, view.view_camera->offset.y, 0.0f});
}

void Renderer2D::render_frame(const RenderContext &ctx) {
    ASSERT_DEVICE_READY();
    m_rd->begin_frame();

    if (m_enabled_render_targets) {
        const auto render_target_size = ctx.view_context->layout.render_target_size;
        if (m_render_target_size != render_target_size) {
            m_render_target_size = render_target_size;
            m_rd->resize_render_target(m_render_target, m_render_target_size);
        }
    }

    /* draw it into the render target */
    render_frame_pass(ctx);
    if (m_enabled_render_targets) {
        /* draw render target into backbuffer */
        m_rd->begin_pass({
            .target = {},
            .viewport = ctx.view_context->layout.presentation_rect,
            .clear_color = Color::BLACK,
        });
        draw_fullscreen_quad(m_rd->get_color_attachment(m_render_target));
        m_rd->end_pass();
    }

    m_rd->end_frame();
}

void Renderer2D::present() {
    m_rd->present();
}

void Renderer2D::render_frame_pass(const RenderContext &ctx) {
    RenderPassApplyDesc pass_desc;
    if (m_enabled_render_targets) {
        /* render to render target */
        pass_desc = {
            .target = m_render_target,
            .viewport = ctx.view_context->layout.render_viewport,
            .clear_color = ctx.clear_color,
        };
    } else {
        /* if render targets are disabled, then
         * just render to the backbuffer directly */
        pass_desc = {
            .target = {},
            .viewport = ctx.view_context->layout.presentation_rect,
            .clear_color = ctx.clear_color,
        };
    }
    m_rd->begin_pass(pass_desc);

    update_view_projection(*ctx.view_context);
    m_rd->set_mvp_matrix({
        .projection = m_matrices.projection,
        .view = m_matrices.view,
    });

    for (const RenderCommand &command : ctx.queue.queue().get()) {
        std::visit(
            Overload{
                /* draw 2D rect command */
                [&](const RenderCommandDraw &draw) {
                    /* TODO: solve texture handle */
                    m_batch->draw_rect({
                        .pos = draw.pos,
                        .size = draw.size,
                        .anchor = draw.anchor,
                        .rotation = draw.rotation,
                        .uv_min = draw.uv_min,
                        .uv_max = draw.uv_max,
                        .color = draw.color,
                        .texture = draw.texture,
                    });
                },
                [&](const RenderCommandDrawText &draw) {
                    /* TODO: this whole command is slow. We are doing a lot of redudant
                     * work per glyph so that m_batch->draw_rect produces the result we
                     * expect. */
                    const Vec2 text_anchor_local = draw.size * draw.anchor;
                    const bool has_rotation = !is_zero_approx(draw.rotation);
                    const float c = has_rotation ? std::cos(draw.rotation) : 1.0f;
                    const float s = has_rotation ? std::sin(draw.rotation) : 0.0f;

                    for (const auto &glyph : ctx.queue.queue().to_span(draw.glyphs)) {
                        const Vec2 rel = (glyph.position - text_anchor_local) * draw.scale;
                        const Vec2 rotated_rel =
                            has_rotation
                                ? Vec2{(rel.x * c) - (rel.y * s), (rel.x * s) + (rel.y * c)}
                                : rel;

                        m_batch->draw_rect({
                            .pos = draw.pos + rotated_rel,
                            .size = glyph.size * draw.scale,
                            .anchor = {0.0f, 0.0f},
                            .rotation = draw.rotation,
                            .uv_min = glyph.uv_min,
                            .uv_max = glyph.uv_max,
                            .color = draw.color,
                            .texture = draw.texture,
                        });
                    }
                },
            },
            command);
    }

    /* @NOTE: must flush before finishing the pass! */
    m_batch->flush();

    m_rd->end_pass();
}

void Renderer2D::init_fullscreen_quad() {
    LOG_TRACE("Renderer2D: initializing fullscreen quad...");

    struct BatchVertex2D {
        Vec2 uv;
        Color color;
        Vec3 position;
    };

    static constexpr std::array<VertexAttribute, 3> attrib{{
        {.semantic = VertexAttribute::Semantic::POSITION, .format = VertexAttribute::Format::FLOAT3, .offset = offsetof(BatchVertex2D, position)},
        {.semantic = VertexAttribute::Semantic::TEXCOORD, .format = VertexAttribute::Format::FLOAT2, .offset = offsetof(BatchVertex2D, uv)},
        {.semantic = VertexAttribute::Semantic::COLOR, .format = VertexAttribute::Format::RGBA8888, .offset = offsetof(BatchVertex2D, color)},
    }};

    m_fullscreen_quad.pipeline = m_rd->create_pipeline({
        .blending = {
            .enabled = false,
        },
        .index_format = IndexFormat::UINT8,
        .vertex_layout = {
            .attributes = attrib,
            .stride = sizeof(BatchVertex2D),
        },
    });
    ASSERT(m_fullscreen_quad.pipeline);

    static constexpr BatchVertex2D vertex_data[] = {
        {.uv = {0.0f, 0.0f}, .color = Color{0xFFFFFFFF}, .position = {-1.0f, -1.0f, 0.0f}},
        {.uv = {1.0f, 0.0f}, .color = Color{0xFFFFFFFF}, .position = {1.0f, -1.0f, 0.0f}},
        {.uv = {1.0f, 1.0f}, .color = Color{0xFFFFFFFF}, .position = {1.0f, 1.0f, 0.0f}},
        {.uv = {0.0f, 1.0f}, .color = Color{0xFFFFFFFF}, .position = {-1.0f, 1.0f, 0.0f}},
    };
    static constexpr uint8_t index_data[] = {
        // clang-format off
            0, 1, 2,
            2, 3, 0
        // clang-format on
    };

    m_fullscreen_quad.vertices = m_rd->create_buffer({
        .type = BufferType::VERTEX,
        .usage = BufferUsage::STATIC,
        .size = sizeof(vertex_data),
        .ptr = vertex_data,
    });
    ASSERT(m_fullscreen_quad.vertices);

    m_fullscreen_quad.indices = m_rd->create_buffer({
        .type = BufferType::INDEX,
        .usage = BufferUsage::STATIC,
        .size = sizeof(index_data),
        .ptr = index_data,
    });
    ASSERT(m_fullscreen_quad.indices);

    m_fullscreen_quad.sampler = m_rd->create_sampler({
        .filter = {
            .mag = TextureFilter::NEAREST,
            .min = TextureFilter::LINEAR,
        },
    });
    ASSERT(m_fullscreen_quad.sampler);

    m_fullscreen_quad.init = true;
}

void Renderer2D::close_fullscreen_quad() {
    ASSERT(m_fullscreen_quad.init, "Attempted to close fullscreen quad without having it initialized!");
    LOG_TRACE("Renderer2D: closing fullscreen quad...");
    m_rd->destroy_sampler(m_fullscreen_quad.sampler);
    m_rd->destroy_buffer(m_fullscreen_quad.indices);
    m_rd->destroy_buffer(m_fullscreen_quad.vertices);
    m_rd->destroy_pipeline(m_fullscreen_quad.pipeline);
    m_fullscreen_quad.init = false;
}

void Renderer2D::draw_fullscreen_quad(TextureHandle texture) {
    ASSERT(m_fullscreen_quad.init, "Attempted to draw fullscreen quad without initing it!");

    m_rd->set_pipeline(m_fullscreen_quad.pipeline);
    m_rd->set_mvp_matrix({}); /* use normalized coords */
    m_rd->set_draw_buffers({
        .vertex = m_fullscreen_quad.vertices,
        .index = m_fullscreen_quad.indices,
    });
    m_rd->set_texture(0, texture, m_fullscreen_quad.sampler);

    m_rd->draw_elements(6);
}

/* ================== *
 *       Other        *
 * ================== */

void Renderer2D::on_screen_resized(const Vec2i &screen_size) {
    ASSERT_DEVICE_READY();
    ASSERT(screen_size.x > 0 && screen_size.y > 0, "Width & height must not be 0.");
    m_screen_viewport = m_rd->build_viewport(screen_size);
}

/* ================================== *
 *     Initialization/termination     *
 * ================================== */

Renderer2D::Renderer2D() = default;
Renderer2D::~Renderer2D() {
    if (m_rd) {
        close_device();
    }
}
bool Renderer2D::init_device() {
    m_textures = std::make_unique<TextureStore>(m_rd.get());

    /* create projection & view */
    m_matrices.projection = m_rd->create_matrix();
    m_matrices.view = m_rd->create_matrix();

    /* initialize batching */
    m_batch.emplace(m_rd.get(), m_textures.get());
    m_batch->init();

    /* initialize screen size */
    const Vec2i initial_size = m_rd->get_screen_size();
    on_screen_resized(initial_size);

    m_render_target = m_rd->create_render_target({
        .size = initial_size,
    });
    if (m_render_target) {
        m_enabled_render_targets = true;
        init_fullscreen_quad();
    }

    return true;
}

void Renderer2D::close_device() {
    ASSERT_DEVICE_READY();

    m_textures.reset();
    m_batch.reset();

    if (m_render_target) {
        m_rd->destroy_render_target(m_render_target);
        close_fullscreen_quad();
    }

    /* remove projection & view */
    m_rd->destroy_matrix(m_matrices.projection);
    m_rd->destroy_matrix(m_matrices.view);

    m_rd.reset();
}

Renderer2D::Renderer2D(Renderer2D &&rhs) noexcept = default;
Renderer2D &Renderer2D::operator=(Renderer2D &&rhs) noexcept = default;
