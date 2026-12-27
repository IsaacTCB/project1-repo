#pragma once

#include "core/assertion.h"
#include "runtime/app/application.h"
#include "scene.h"

#include <memory>
#include <unordered_map>

class SceneManager : public ISceneManager {
public:
    explicit SceneManager(const IApplication::Servers &s)
        : m_servers(s) {}

    explicit SceneManager(SceneManager &&rhs) = delete;
    SceneManager &operator=(SceneManager &&rhs) = delete;

    void set_scene(const std::string &name, SceneFactory factory) {
        m_factories.emplace(name, std::move(factory));
    }

    void set_default_scene(SceneFactory factory) {
        m_default_factory = std::move(factory);
    }

    void update(UpdateContext &ctx) {
        /* honor the scene swap request, if any. */
        if (m_pending_factory && *m_pending_factory) {
            auto tmp = std::move(m_scene);
            m_scene.reset(create_scene(*m_pending_factory));
            m_pending_factory = nullptr;
        }

        /* switch to default scene, if none is present */
        if (!m_scene) {
            ASSERT(m_default_factory);
            m_scene.reset(create_scene(m_default_factory));
        }

        m_scene->on_update(ctx);
    }

    void draw(RenderContext &ctx) {
        if (!m_scene) {
            return;
        }
        m_scene->on_draw(ctx);
    }

    void switch_to(const std::string &name) override {
        if (name.empty()) {
            m_pending_factory = &m_default_factory;
            return;
        }

        auto it = m_factories.find(name);
        if (it == m_factories.end()) {
            LOG_CRITICAL("Unable to swap to '{}': scene does not exist!", name);
            ASSERT(false, "attempted to switch into a non-existing scene.");
            return;
        }
        m_pending_factory = &it->second;
    }

    std::vector<std::string> list_scenes() const override {
        std::vector<std::string> names;
        names.reserve(m_factories.size());
        for (const auto &[k, v] : m_factories) {
            names.push_back(k);
        }
        return names;
    }

private:
    IScene *create_scene(SceneFactory &factory) {
        auto *scene = factory(m_servers);
        scene->set_manager(this);
        return scene;
    }

private:
    std::unordered_map<std::string, SceneFactory> m_factories;

    std::unique_ptr<IScene> m_scene;
    IApplication::Servers m_servers;

    SceneFactory m_default_factory;
    SceneFactory *m_pending_factory = nullptr;
};
