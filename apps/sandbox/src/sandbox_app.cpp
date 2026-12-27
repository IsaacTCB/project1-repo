#include "core/input/gamepad.h"
#include "core/logger.h"
#include "core/math/random.h"
#include "core/view_context_2d.h"
#include "runtime/app/application.h"
#include "runtime/camera_2d_utils.h"

#include "scene_manager.h"
#include "scenes/main/main.h"
#include "scenes/menu/menu.h"

#include <optional>

class SandboxApplication : public IApplication {
    DECLARE_APP(SandboxApplication);

public:
    void configure(ApplicationConfig &config) override {
        constexpr Vec2i VIEWPORT_SIZE = {480, 270};

        config.display = {
            .caption = "Sandbox",
            .size = VIEWPORT_SIZE * 3,
            .resizable = true,
        };

        config.view = {
            /* desired camera view size */
            .logical_size = Vec2{VIEWPORT_SIZE},

            /* pixelated viewport, results in a retro feel. */
            .mode = PresentationMode::FIXED_RESOLUTION,

            /* viewport expands to fill the window's total width */
            .aspect = AspectPolicy::KEEP_HEIGHT,
        };
    }

    void on_init() override {
        Random::randomize();

        m_scenes.emplace(m_servers);
        m_scenes->set_default_scene(MenuSceneFactory::get());

        m_scenes->set_scene("Main", [](auto &servers) {
            return MainSceneFactory::get()(servers);
        });
    }

    void on_update(UpdateContext &ctx) override {
        /* return to menu button
         * ESC on keyboard, Select/Back on Gamepad */
        bool reset = m_servers.input.is_key_just_pressed(Input::Key::Scancode::ESCAPE);
        m_servers.input.pad_foreach([&](auto device) -> bool {
            if (m_servers.input.is_pad_button_just_pressed(device, Input::Gamepad::Buttons::BACK)) {
                reset = true;
                return true;
            }
            return false;
        });
        if (reset) {
            m_scenes->switch_to({});
        }

        m_scenes->update(ctx);
    }

    void on_draw(RenderContext &ctx) override {
        m_scenes->draw(ctx);

        // static ViewContext2D s_view_ctx;
        // static Camera2D s_camera{};
        // s_camera.anchor = Camera2D::AnchorMode::TOP_LEFT;
        //
        // s_view_ctx = Camera2DUtils::build_view_context(s_camera, *ctx.frame.view_layout);
        // ctx.view_context = &s_view_ctx;
    }

    void on_close() override {
        m_scenes.reset();
        LOG_INFO("Application ended!");
    }

private:
    ViewContext2D m_view_context;
    std::optional<SceneManager> m_scenes;
};

SET_APP(SandboxApplication);
