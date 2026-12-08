#pragma once
#include <glm/glm.hpp>

struct Ray {
        glm::vec3 origin;
        glm::vec3 direction;
        float time = 0.0f;
};
