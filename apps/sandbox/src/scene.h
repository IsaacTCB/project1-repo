#pragma once

#include "runtime/app/application.h"
#include <functional>
#include <string>

struct UpdateContext;
struct RenderContext;

class ISceneManager {
public:
    virtual ~ISceneManager() = default;
    virtual void switch_to(const std::string &name) = 0;
    [[nodiscard]] virtual std::vector<std::string> list_scenes() const = 0;
};

class IScene {
public:
    virtual ~IScene() = default;

    virtual void on_update(UpdateContext &ctx) = 0;
    virtual void on_draw(RenderContext &ctx) = 0;

public:
    void set_manager(ISceneManager *manager) {
        m_manager = manager;
    }

protected:
    IScene(IApplication::Servers &servers)
        : m_servers(servers) {}
    IApplication::Servers &m_servers;
    ISceneManager *m_manager;
};

using SceneFactory = std::function<IScene *(IApplication::Servers &)>;
