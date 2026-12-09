#include "cone.h"
#include <cmath>
#include <numbers>
#include <limits>
Hit Cone::intersect(const Ray &ray) const {
    Hit sideHit = intersectSide(ray);
    Hit capHit = intersectCap(ray);

    if (!sideHit.hit)
        return capHit;

    if (!capHit.hit)
        return sideHit;

    return sideHit.t < capHit.t ? sideHit : capHit;
}

Hit Cone::intersectSide(const Ray &ray) const {
    const glm::vec3 &P = ray.origin;
    const glm::vec3 &d = ray.direction;
    const float INFINITE = std::numeric_limits<float>::infinity();

    float A = d.x * d.x + d.z * d.z - .25f * d.y * d.y;
    float B = 2.0f * (P.x * d.x + P.z * d.z) + .5f * (.5f - P.y) * d.y;
    float C = P.x * P.x + P.z * P.z - .25f * (.5f - P.y) * (.5f - P.y);

    float t1 = INFINITE;
    float t2 = INFINITE;

    // x^2 + z^2 = (.5 - y)^2 / 4
    if (std::abs(A) > 0) {
        float discriminant = B * B - 4.0f * A * C;
        if (discriminant >= 0.0f) {
            t1 = (-B - std::sqrt(discriminant)) / (2.0f * A);
            t2 = (-B + std::sqrt(discriminant)) / (2.0f * A);
        }
    } else if (std::abs(B) > 0) {
        t1 = -C / B;
    }

    if (std::isfinite(t1)) {
        glm::vec3 p1 = P + t1 * d;
        if (p1.y > .5f || p1.y < -.5f)
            t1 = INFINITE;
    }

    if (std::isfinite(t2)) {
        glm::vec3 p2 = P + t2 * d;
        if (p2.y > .5f || p2.y < -.5f)
            t2 = INFINITE;
    }

    // tossing intersects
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

    glm::vec3 normal;

    // on curved
    glm::vec3 p = P + closest * d;

    normal = glm::vec3(2.0f * p.x, (.5f - p.y) / 2.0f, 2.0f * p.z);

    // on tip
    if (glm::dot(normal, normal) > 0)
        normal = glm::normalize(normal);
    else
        normal = glm::vec3(0, 1, 0);

    Hit result;
    result.hit = true;
    result.t = closest;
    result.normal = normal;

    return result;
}

Hit Cone::intersectCap(const Ray &ray) const {
    const glm::vec3 &P = ray.origin;
    const glm::vec3 &d = ray.direction;
    const float INFINITE = std::numeric_limits<float>::infinity();

    float t3 = INFINITE;

    // bottom cap, t3
    if (std::abs(d.y) > 1e-8f) {
        t3 = (-0.5f - P.y) / d.y;

        glm::vec3 p3 = P + t3 * d;

        if (p3.x * p3.x + p3.z * p3.z > 0.25f)
            t3 = INFINITE;
    }

    if (t3 <= 0 || !std::isfinite(t3))
        return {};

    Hit result;
    result.hit = true;
    result.t = t3;
    result.normal = glm::vec3(0, -1, 0);

    return result;
}

glm::vec2 Cone::getUV(const glm::vec3 &p) const {
    // again, from lecture slides
    double PI = std::numbers::pi;

    if (std::abs(p.y + 0.5f) < 1e-4f) {
        float u = p.x + 0.5f;
        float v = p.z + 0.5f;
        return glm::vec2(u, v);
    }

    float theta = std::atan2(p.z, p.x);

    float u;
    if (theta < 0)
        u = -theta / (2.0f * PI);
    else
        u = 1.0f - theta / (2.0f * PI);

    float v = p.y + 0.5f;

    return glm::vec2(u, v);
}

UVDerivatives Cone::getUVDerivatives(const glm::vec3 &p,
                                     const glm::vec3 &normal) const {

    // bottom cap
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

std::tuple<glm::vec3, glm::vec3> Cone::getSurfaceDerivative(const glm::vec3 &point) const {
    float eps = 1e-5f;
    float pi = std::numbers::pi;

    //bottom cap
    if (std::abs(point[1] + 0.5f) < 1e-4f) {
        return {glm::vec3(1,0,0), glm::vec3(0,0,1)};
    }
    //cone wall
    else {
        float radius = 0.5f * (0.5f - point[1]);

        if (radius < eps) {
            return {glm::vec3(0.0f), glm::vec3(0.0f)};
        }

        float xU = 2.0f * pi * point[2];
        float zU = -2.0f * pi * point[0];
        glm::vec3 pU = glm::vec3(xU, 0.0f, zU);

        float xV = -0.5f * point[0]/radius;
        float zV = -0.5f * point[2]/radius;
        glm::vec3 pV = glm::vec3(xV, 1.0f, zV);

        return {pU, pV};
    }
}

glm::vec3 Cone::getNormalDifferential(const glm::vec3 &p,
                                      const glm::vec3 &normal,
                                      const glm::vec3 &dp) const {

    // flat bottom cap
    if (normal.y < -0.9f)
        return glm::vec3(0.0f);

    // gradient of the cone's implicit equation
    glm::vec3 gradient(2.0f * p.x, 0.5f * (0.5f - p.y), 2.0f * p.z);

    float length = glm::length(gradient);

    // undefined normal at the apex
    if (length < 1e-6f)
        return glm::vec3(0.0f);

    // derivative of the gradient
    glm::vec3 dGradient(2.0f * dp.x, -0.5f * dp.y, 2.0f * dp.z);

    glm::vec3 n = glm::normalize(gradient);

    // derivative of the normalized surface normal
    return (dGradient - n * glm::dot(n, dGradient)) / length;
}
