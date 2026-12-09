#include "cube.h"
#include <cmath>
#include <glm/geometric.hpp>
#include <limits>
#include <qtransform.h>

Hit Cube::intersect(const Ray &ray) const {
    // https://en.wikipedia.org/wiki/Slab_method
    // for each axis, bound by -.5 <= axis <= .5 for x y and z
    // plan - find two points of ray intersect (tclose and tfar) for each axis,
    // then the intersection on cube is where all three intervals overlap

    float tClose = -std::numeric_limits<float>::infinity();
    float tFar = std::numeric_limits<float>::infinity();
    glm::vec3 closeNormal(0.0f);
    glm::vec3 farNormal(0.0f);

    if (!findSlabIntersections(ray, tClose, tFar, closeNormal, farNormal))
        return {};

    float t;
    glm::vec3 normal;

    // more messy swaps
    if (tClose > 0) {
        t = tClose;
        normal = closeNormal;
    } else {
        t = tFar;
        normal = farNormal;
    }

    if (t <= 0 || !std::isfinite(t))
        return {};

    Hit result;
    result.hit = true;
    result.t = t;
    result.normal = tClose > 0 ? closeNormal : farNormal;
    return result;
}

bool Cube::findSlabIntersections(const Ray &ray, float &tClose, float &tFar,
                                 glm::vec3 &closeNormal,
                                 glm::vec3 &farNormal) const {
    for (int axis = 0; axis < 3; axis++) {
        float origin = ray.origin[axis];
        float direction = ray.direction[axis];

        if (std::abs(direction) <= 0) { // make sure to check if parallel
            if (origin < -.5f || origin > .5f)
                return false;
            continue;
        }

        // the eq - .5 or -.5 - origin, all divided by direction
        float t0 = (-.5f - origin) / direction;
        float t1 = (.5f - origin) / direction;

        // surface normal
        glm::vec3 n0(0.0f);
        glm::vec3 n1(0.0f);

        // gen according normals - x for instance is [-1,0,0] or for pos [1, 0,
        // 0]
        n0[axis] = -1.0f;
        n1[axis] = 1.0f;

        if (t0 > t1) {
            std::swap(t0, t1);
            std::swap(n0, n1);
        }

        if (t0 > tClose) {
            // direction is flipped (ray is coming from other side), swap in
            // that case
            tClose = t0;
            closeNormal = n0;
        }

        if (t1 < tFar) {
            tFar = t1;
            farNormal = n1;
        }

        if (tClose > tFar)
            return false;
    }

    return true;
}

glm::vec2 Cube::getUV(const glm::vec3 &p) const {
    float u = 0.0f;
    float v = 0.0f;

    // x
    if (std::abs(p.x) >= std::abs(p.y) && std::abs(p.x) >= std::abs(p.z)) {
        // right
        if (p.x > 0) {
            u = 0.5f - p.z;
            v = p.y + 0.5f;
            // left
        } else {
            u = p.z + 0.5f;
            v = p.y + 0.5f;
        }
    } else if (std::abs(p.y) >= std::abs(p.z)) {
        // y
        if (p.y > 0) {
            // right
            u = p.x + 0.5f;
            v = 0.5f - p.z;
        } else {
            // left
            u = p.x + 0.5f;
            v = p.z + 0.5f;
        }
    } else {
        // z
        if (p.z > 0) {
            // front +z
            u = p.x + 0.5f;
            v = p.y + 0.5f;
        } else {
            // back -z
            u = 0.5f - p.x;
            v = p.y + 0.5f;
        }
    }

    return glm::vec2(u, v);
}

UVDerivatives Cube::getUVDerivatives(const glm::vec3 &p,
                                     const glm::vec3 &normal) const {

    glm::vec3 n = glm::abs(normal);

    // X faces
    if (n.x >= n.y && n.x >= n.z) {
        if (normal.x > 0.0f)
            return {glm::vec3(0, 0, -1), glm::vec3(0, 1, 0)};

        return {glm::vec3(0, 0, 1), glm::vec3(0, 1, 0)};
    }

    // Y faces
    if (n.y >= n.x && n.y >= n.z) {
        if (normal.y > 0.0f)
            return {glm::vec3(1, 0, 0), glm::vec3(0, 0, -1)};

        return {glm::vec3(1, 0, 0), glm::vec3(0, 0, 1)};
    }

    // Z faces
    if (normal.z > 0.0f)
        return {glm::vec3(1, 0, 0), glm::vec3(0, 1, 0)};

    return {glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0)};
}
std::tuple<glm::vec3, glm::vec3>
Cube::getSurfaceDerivative(const glm::vec3 &point) const {
    // x faces
    if (std::abs(point[0]) >= std::abs(point[1]) &&
        std::abs(point[0]) >= std::abs(point[2])) {

        // right x face
        if (point[0] > 0) {
            return {glm::vec3(0, 0, -1), glm::vec3(0, 1, 0)};
        }
        // left xface
        else {
            return {glm::vec3(0, 0, 1), glm::vec3(0, 1, 0)};
        }
    }
    // y faces
    else if (std::abs(point[1]) >= std::abs(point[2])) {
        // top y face
        if (point[1] > 0) {
            return {glm::vec3(1, 0, 0), glm::vec3(0, 0, -1)};
        }
        // bottom y face
        else {
            return {glm::vec3(1, 0, 0), glm::vec3(0, 0, 1)};
        }
    }
    // front z face
    else if (point[2] > 0) {
        return {glm::vec3(1, 0, 0), glm::vec3(0, 1, 0)};
    }
    // back z face
    else {
        return {glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0)};
    }
}

// yay
glm::vec3 Cube::getNormalDifferential(const glm::vec3 &p,
                                      const glm::vec3 &normal,
                                      const glm::vec3 &dp) const {

    return glm::vec3(0.0f);
}
