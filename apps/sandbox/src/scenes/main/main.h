#pragma once

#include "../../scene.h"

struct MainSceneFactory {
    MainSceneFactory() = delete;
    static SceneFactory get();
};
