#pragma once
#include "../utils/imagereader.h"
#include "../utils/scenedata.h"
#include <glm/glm.hpp>
#include <limits>
struct SceneObject;
struct Hit {
        float t = std::numeric_limits<float>::
            infinity(); // taken from
                        // https://stackoverflow.com/questions/8690567/setting-an-int-to-infinity-in-c
        glm::vec3 normal{0.0f};
        bool hit = false;
};

struct WorldHit {
        bool hit = false;

        float t = std::numeric_limits<float>::infinity();
        const SceneObject *object = nullptr;
        glm::vec3 position{0.0f};
        glm::vec3 normal{0.0f};
        glm::vec3 localPosition{0.0f};
        glm::vec3 localNormal{0.0f};
        // universal way to give UV coord in shade() in raytracer
        glm::vec2 uv{0.0f};
        const Image *texture = nullptr;

        const SceneMaterial *material = nullptr;
};
