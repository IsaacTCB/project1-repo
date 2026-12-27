#pragma once

#include "../../scene.h"

struct MenuSceneFactory {
    MenuSceneFactory() = delete;
    static SceneFactory get();
};
