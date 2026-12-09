#pragma once
#include "primitive.h"

class Cube : public Primitive {
    public:
        Hit intersect(const Ray &ray) const override;

        glm::vec2 getUV(const glm::vec3 &localPosition) const override;
        UVDerivatives getUVDerivatives(const glm::vec3 &p,
                                       const glm::vec3 &normal) const override;
        std::tuple<glm::vec3, glm::vec3> getSurfaceDerivative(const glm::vec3 &point) const override;
        glm::vec3 getNormalDifferential(const glm::vec3 &p,
                                        const glm::vec3 &normal,
                                        const glm::vec3 &dp) const override;

    private:
        bool findSlabIntersections(const Ray &ray, float &tClose, float &tFar,
                                   glm::vec3 &closeNormal,
                                   glm::vec3 &farNormal) const;
};
