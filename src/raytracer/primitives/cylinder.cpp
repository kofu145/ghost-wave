

#include "cylinder.h"
#include "glm/geometric.hpp"
#include <cmath>
#include <limits>
#include <numbers>

Hit Cylinder::intersect(const Ray &ray) const {
    Hit sideHit = intersectSide(ray);
    Hit capHit = intersectCaps(ray);

    if (!sideHit.hit)
        return capHit;

    if (!capHit.hit)
        return sideHit;

    return sideHit.t <= capHit.t ? sideHit : capHit;
}

Hit Cylinder::intersectSide(const Ray &ray) const {
    // x^2 + z^2 - 1 = 0
    // the implementation here is pretty much just nabbed straight from
    // the lecture slides, to toss intersections we'll lazily set to infinity
    // since inf can't be nearer to us than closest defining P and d for ray eq
    const glm::vec3 &P = ray.origin;
    const glm::vec3 &d = ray.direction;
    const float INFINITE = std::numeric_limits<float>::infinity();

    float t1 = INFINITE;
    float t2 = INFINITE;

    // quadratic formula coefficients
    float A = d.x * d.x + d.z * d.z;
    float B = 2.0f * (P.x * d.x + P.z * d.z);
    float C = P.x * P.x + P.z * P.z - .25f;

    if (A > 0.0f) {
        float discriminant = B * B - 4.0f * A * C;

        if (discriminant >= 0.0f) {
            t1 = (-B - std::sqrt(discriminant)) / (2.0f * A);
            t2 = (-B + std::sqrt(discriminant)) / (2.0f * A);

            // intersecting between the caps
            glm::vec3 p1 = P + t1 * d;
            glm::vec3 p2 = P + t2 * d;
            if (p1.y > 0.5f || p1.y < -0.5f)
                t1 = INFINITE;

            if (p2.y > 0.5f || p2.y < -0.5f)
                t2 = INFINITE;
        }
    }

    // smallest valid t to get closest intersect
    float ts[2] = {t1, t2};

    float closest = INFINITE;
    int closestIdx = -1;
    for (int i = 0; i < 2; i++) {
        if (ts[i] > 0 && ts[i] < closest) {
            closest = ts[i];
            closestIdx = i;
        }
    }

    if (closestIdx == -1)
        return {};

    // calcing normal guh
    // curved on radial surface
    glm::vec3 p = P + closest * d;
    glm::vec3 normal = glm::normalize(glm::vec3(p.x, 0.0f, p.z));

    Hit result;
    result.hit = true;
    result.t = closest;
    result.normal = normal;

    return result;
}

Hit Cylinder::intersectCaps(const Ray &ray) const {
    const glm::vec3 &P = ray.origin;
    const glm::vec3 &d = ray.direction;
    const float INFINITE = std::numeric_limits<float>::infinity();

    float t3 = INFINITE;
    float t4 = INFINITE;

    // top and bottom cap
    if (std::abs(d.y) > 0.0f) {
        t3 = (0.5f - P.y) / d.y;
        glm::vec3 p3 = P + t3 * d;
        // x^2 + z^2 > .25f
        if (p3.x * p3.x + p3.z * p3.z >
            .25f) // .25f since radius is .5, and not 1 like in the slides
            t3 = INFINITE;

        t4 = (-0.5f - P.y) / d.y;
        glm::vec3 p4 = P + t4 * d;
        if (p4.x * p4.x + p4.z * p4.z > .25f)
            t4 = INFINITE;
    }

    // smallest valid t to get closest intersect
    float ts[2] = {t3, t4};

    float closest = INFINITE;
    int closestIdx = -1;
    for (int i = 0; i < 2; i++) {
        if (ts[i] > 0 && ts[i] < closest) {
            closest = ts[i];
            closestIdx = i;
        }
    }

    if (closestIdx == -1)
        return {};

    // calcing normal guh
    // note for future self: impl on top, bottom, then the radial surface normal
    // out

    glm::vec3 normal;
    // top
    if (closestIdx == 0) {
        normal = glm::vec3(0.0f, 1.0f, 0.0f);
    }
    // bottom
    else {
        normal = glm::vec3(0.0f, -1.0f, 0.0f);
    }

    Hit result;
    result.hit = true;
    result.t = closest;
    result.normal = normal;

    return result;
}

glm::vec2 Cylinder::getUV(const glm::vec3 &p) const {
    double PI = std::numbers::pi;

    float u, v;
    // lecture slide calcs:
    // https://drive.google.com/file/d/1P2XoKKmVFPvPuTk3pKNZeBqi_n135VTk/view
    // bottom right of slide: if theta < 0, then u = -theta/2pi, otherwise 1 -
    // theta/2pi
    // curved surface
    if (p.x * p.x + p.z * p.z >= p.y * p.y) {
        // same angular mapping from lecture slides
        float theta = std::atan2(p.z, p.x);

        if (theta < 0)
            u = -theta / (2.0f * PI);
        else
            u = 1.0f - theta / (2.0f * PI);

        // height from [-.5, .5] to [0, 1]
        v = p.y + 0.5f;
    }
    // top cap
    else if (p.y > 0) {
        u = p.x + 0.5f;
        v = 0.5f - p.z;
    }
    // bottom cap
    else {
        u = p.x + 0.5f;
        v = p.z + 0.5f;
    }

    return glm::vec2(u, v);
}

UVDerivatives Cylinder::getUVDerivatives(const glm::vec3 &p,
                                         const glm::vec3 &normal) const {

    // top cap: u = x + .5, v = .5 - z
    if (normal.y > 0.9f)
        return {glm::vec3(1, 0, 0), glm::vec3(0, 0, -1)};

    // bottom cap: u = x + .5, v = z + .5
    if (normal.y < -0.9f)
        return {glm::vec3(1, 0, 0), glm::vec3(0, 0, 1)};

    // curved surface
    const float PI = std::numbers::pi_v<float>;

    float xz2 = p.x * p.x + p.z * p.z;
    float scale = 1.0f / (2.0f * PI * std::max(xz2, 1e-8f));

    glm::vec3 du(p.z * scale, 0.0f, -p.x * scale);
    glm::vec3 dv(0.0f, 1.0f, 0.0f);

    return {du, dv};
}

std::tuple<glm::vec3, glm::vec3> Cylinder::getSurfaceDerivative(const glm::vec3 &point) const {
    float pi = std::numbers::pi;

    //cylinder wall
    if (point[0]*point[0] + point[2]*point[2] >= point[1]*point[1]) {
        glm::vec3 pV = glm::vec3(0,1,0);

        float xU = 2.0f * pi * point[2];
        float zU = -2.0f * pi * point[0];

        glm::vec3 pU = glm::vec3(xU, 0.0f, zU);

        return {pU, pV};
    }

    //top cap
    else if (point[1] > 0) {
        return {glm::vec3(1,0,0), glm::vec3(0,0,-1)};
    }
    //bottom cap
    else {
        return {glm::vec3(1,0,0), glm::vec3(0,0,1)};
    }

}

glm::vec3 Cylinder::getNormalDifferential(const glm::vec3 &p,
                                          const glm::vec3 &normal,
                                          const glm::vec3 &dp) const {

    // flat caps
    if (std::abs(normal.y) > 0.9f)
        return glm::vec3(0.0f);

    // curved side
    glm::vec3 radial(p.x, 0.0f, p.z);
    float radius = glm::length(radial);

    if (radius < 1e-6f)
        return glm::vec3(0.0f);

    glm::vec3 n = glm::normalize(radial);
    glm::vec3 dr(dp.x, 0.0f, dp.z);

    return (dr - n * glm::dot(n, dr)) / radius;
}
