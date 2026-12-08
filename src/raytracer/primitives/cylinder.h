#pragma once
#include "primitive.h"

class Cylinder : public Primitive {
    public:
        Hit intersect(const Ray &ray) const override;

        glm::vec2 getUV(const glm::vec3 &localPosition) const override;
        UVDerivatives getUVDerivatives(const glm::vec3 &p,
                                       const glm::vec3 &normal) const override;
        glm::vec3 getNormalDifferential(const glm::vec3 &p,
                                        const glm::vec3 &normal,
                                        const glm::vec3 &dp) const override;

    private:
        Hit intersectSide(const Ray &ray) const;
        Hit intersectCaps(const Ray &ray) const;
};
