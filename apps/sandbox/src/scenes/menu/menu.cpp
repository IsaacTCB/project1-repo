#include "menu.h"

#include "core/camera.h"
#include "core/input/mouse.h"
#include "core/logger.h"
#include "core/math/vec2.h"
#include "core/math/vec2i.h"
#include "core/view_context_2d.h"

#include "runtime/app/context/frame_context.h"
#include "runtime/camera_2d_utils.h"
#include "runtime/fonts/text_layout.h"
#include "runtime/input_service.h"
#include "ui_pad.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace {

constexpr int UI_MARGIN = 12;

struct Rect2i {
    Vec2i pos, size;

    [[nodiscard]] Vec2i max() const { return (pos + size); };

    [[nodiscard]] bool is_inside(Vec2i point) const {
        const auto m = max();
        return (point.x >= pos.x && point.x < m.x) &&
               (point.y >= pos.y && point.y < m.y);
    }

    [[nodiscard]] bool is_inside(Vec2 point) const {
        const auto m = max();
        return (point.x >= static_cast<float>(pos.x) && point.x < static_cast<float>(m.x)) &&
               (point.y >= static_cast<float>(pos.y) && point.y < static_cast<float>(m.y));
    }
};

class MenuScene final : public IScene {
public:
    explicit MenuScene(IApplication::Servers &servers)
        : IScene(servers) {
        /* load font and disable texture filtering */
        m_font = m_servers.asset.get_font("assets/public_pixel.fnt", 0);
        if (m_font) {
            m_font->atlas().set_filter(TextureFilterOverride::NEAREST);
        }

        m_camera = {
            .position = Vec2{},
            .offset = Vec2{},
            .rotation = 0.0f,
            .zoom = 1.0f,
            .anchor = Camera2D::AnchorMode::TOP_LEFT,
        };
    }

    ~MenuScene() override = default;

    void on_update(UpdateContext &ctx) override {
        /* HACK: m_manager only gets right after object gets constructed.
         * That's why this is on_update() rather than the constructor. */
        if (m_scenes.empty()) {
            m_scenes = m_manager->list_scenes();
            std::ranges::reverse(m_scenes);
        }

        /* this view context object gets recycled
         * by the on_render() function! this way
         * we don't need to waste time building
         * the same view context twice */
        m_view_context = Camera2DUtils::build_view_context(
            m_camera, *ctx.frame.view_layout);

        if (m_activated_item >= 0) {
            LOG_TRACE("pressed on '{}'", m_scenes[m_activated_item]);
            m_manager->switch_to(m_scenes[m_activated_item]);
        }

        /* update input */
        m_pad = {};
        m_pad.update(m_servers.input);

        /* update menu cursor from input */
        if (!m_scenes.empty()) {
            const int move = static_cast<int>(m_pad.down) -
                             static_cast<int>(m_pad.up);

            if (move != 0) {
                if (m_hovered_item < 0) {
                    m_hovered_item = 0;
                } else {
                    if (move < 0 && m_hovered_item == 0) {
                        m_hovered_item = static_cast<int>(m_scenes.size()) - 1;
                    } else if (move > 0 && m_hovered_item >= static_cast<int>(m_scenes.size()) - 1) {
                        m_hovered_item = 0;
                    } else {
                        m_hovered_item += move;
                    }
                }
            }

            if (m_hovered_item >= 0 && m_pad.confirm) {
                m_activated_item = m_hovered_item;
            }
        }
    };

    /* this function is unefficient, because it recalculates multiple
     * text layout on every frame even when it isn't needed */
    void on_draw(RenderContext &ctx) override {
        ctx.clear_color = Color{0x1c262bff};
        ctx.view_context = &m_view_context;

        static TextLayout s_layout;

        /* header */
        const auto &f = m_font.resource();
        Vec2i cursor{UI_MARGIN, UI_MARGIN};

        s_layout.build(f, "proj1 Sandbox");
        ctx.queue.draw_text_layout_ex(s_layout, Color{0x18ccb4ff}, cursor, {2.0f, 2.0f}, {}, 0.0f);
        cursor.y += static_cast<int>(s_layout.size().y * 2.0f) + 2;

        const float screen_width = ctx.view_context->layout.logical_size.x;
        const TextLayoutBuildParams opts = {
            .wrap_width = (screen_width - (UI_MARGIN * 2)),
        };
        s_layout.build(f, "Please select a scene below.", opts);
        ctx.queue.draw_text_layout_ex(s_layout, Color{0xe0e0e0ff}, cursor, {1.0f, 1.0f}, {}, 0.0f);
        cursor.y += static_cast<int>(s_layout.size().y) + 4;

        separator(ctx, cursor.y);
        cursor.y += 4;

        /* main content, draw items as buttons. */

        /* TODO: Ideally, the draw function shouldn't handle input logic.
         * We could rewrite this whole function once we get a nice UI system up an
         * running, but until then this will do. It's mostly a debug thing anyway. */
        const auto mouse_coords = get_mouse_coords();
        const auto mouse_clicked = m_servers.input.is_mouse_button_just_released(Input::Mouse::Buttons::LEFT);
        for (int i = 0; std::cmp_less(i, m_scenes.size()); ++i) {
            constexpr auto ACTIVE_COLOR = Color{0x2d575cff};
            constexpr auto IDLE_COLOR = Color{0x161E21FF};

            const auto &scene_id = m_scenes[i];
            Rect2i rect{.pos = cursor, .size = {120, 16}};

            /* uh-oh we are doing on_update() things inside on_draw()! */
            const bool mouse_hovered = rect.is_inside(mouse_coords);
            const bool active = m_hovered_item == i || mouse_hovered;

            if (mouse_clicked && mouse_hovered) {
                m_activated_item = i;
            }

            s_layout.build(f, scene_id, {});
            ctx.queue.draw_color(active ? ACTIVE_COLOR : IDLE_COLOR, rect.pos, rect.size);
            ctx.queue.draw_text_layout_ex(
                s_layout, Color{},
                cursor + Vec2i{(Vec2{rect.size} - s_layout.size()) * 0.5f},
                {1.0f, 1.0f}, {}, 0.0f);
            cursor.y += rect.size.y + 4;
        }
    };

    void separator(RenderContext &ctx, int &cursor_y) {
        constexpr int X_PADDING = 4;
        const int screen_width = static_cast<int>(ctx.view_context->layout.logical_size.x);
        ctx.queue.draw_color_ex(Color{0xFFFFFF10}, {UI_MARGIN - X_PADDING, cursor_y}, {screen_width - (UI_MARGIN * 2) + (X_PADDING * 2), 1}, {}, 0.0f);
        cursor_y += 2;
    }

private:
    [[nodiscard]]
    Vec2 get_mouse_coords() {
        Vec2 screen_pos = m_servers.input.get_mouse_pos();
        return m_view_context.screen_to_world(screen_pos);
    }

    Camera2D m_camera;
    ViewContext2D m_view_context;
    FontRef m_font;

    std::vector<std::string> m_scenes;
    int m_hovered_item = -1;
    int m_activated_item = -1;

    UIPad m_pad = {};
};

} // namespace

SceneFactory MenuSceneFactory::get() {
    return [](IApplication::Servers &servers) {
        return new MenuScene(servers);
    };
}
