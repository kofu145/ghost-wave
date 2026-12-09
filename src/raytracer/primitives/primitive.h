#pragma once
#include "glm/fwd.hpp"
#include "raytracer/hit.h"
#include "raytracer/ray.h"
#include <tuple>

struct UVDerivatives {
        glm::vec3 du{0.0f};
        glm::vec3 dv{0.0f};
};
class Primitive {
    public:
        virtual ~Primitive() = default;

        // ray and normal are in object space
        virtual Hit intersect(const Ray &ray) const = 0;
        virtual glm::vec2 getUV(const glm::vec3 &localPosition) const {
            return glm::vec2(0.0f);
        }
        virtual UVDerivatives
        getUVDerivatives(const glm::vec3 &p, const glm::vec3 &normal) const = 0;

        virtual std::tuple<glm::vec3, glm::vec3> getSurfaceDerivative(const glm::vec3& point) const = 0;

        virtual glm::vec3 getNormalDifferential(const glm::vec3 &p,
                                                const glm::vec3 &normal,
                                                const glm::vec3 &dp) const = 0;
};
