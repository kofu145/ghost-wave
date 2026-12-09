#include "sphere.h"
#include <cmath>
#include <numbers>
#include <glm/geometric.hpp>

Hit Sphere::intersect(const Ray &ray) const {
    // for TA: sphere seemed pretty simple enough to keep on its own, so I
    // didn't split into helper methods - did for the other primitives
    float radius_squared = .25f;

    float A = glm::dot(ray.direction, ray.direction);
    float B = 2.0f * glm::dot(ray.origin, ray.direction);
    float C = glm::dot(ray.origin, ray.origin) - .25f;

    // b^2 -4ac
    float discriminant = B * B - (4.0f * A * C);

    // no hit if discriminant < 0
    if (discriminant < 0.0f) {
        return {};
    }

    // rest of quadratic formula
    float sqrt_disc = std::sqrt(discriminant);
    float t1 = (-B - sqrt_disc) / (2.0f * A);
    float t2 = (-B + sqrt_disc) / (2.0f * A);

    float t = t1;
    // if t1 negative, take t2
    if (t1 <= 0) {
        t = t2;
    }

    // both are negative (no result)
    if (t1 <= 0 && t2 <= 0) {
        return {};
    }

    // otherwise just return t1, closest intersection

    // ray eq: point = origin + t * dir
    glm::vec3 point = ray.origin + t * ray.direction;
    // surfac normal
    glm::vec3 normal = glm::normalize(point);

    Hit result;
    result.hit = true;
    result.t = t;
    result.normal = normal;

    return result;
}

// I originally used wikipedia formula from
// https://en.wikipedia.org/wiki/UV_mapping but it didn't match up, then scoured
// slides again and found what should be(?) the one intended
glm::vec2 Sphere::getUV(const glm::vec3 &localPosition) const {
    double PI = std::numbers::pi;

    glm::vec3 d = glm::normalize(localPosition);

    // this uses the same u mapping as cylinder, P on out - d from the wikipedia
    // notation
    float theta = std::atan2(d.z, d.x);

    float u;
    if (theta < 0)
        u = -theta / (2.0f * PI);
    else
        u = 1.0f - theta / (2.0f * PI);

    // latitude
    float v = 0.5f + std::asin(d.y) / PI;

    return glm::vec2(u, v);
}

UVDerivatives Sphere::getUVDerivatives(const glm::vec3 &p,
                                       const glm::vec3 &normal) const {

    const float PI = std::numbers::pi_v<float>;
    const float radius = 0.5f;

    float xz2 = p.x * p.x + p.z * p.z;

    // longitude derivative; undefined at the poles
    float scale = xz2 > 1e-8f ? 1.0f / (2.0f * PI * xz2) : 0.0f;

    glm::vec3 du(-p.z * scale, 0.0f, p.x * scale);

    // latitude derivative
    float denominator = std::sqrt(std::max(1e-8f, radius * radius - p.y * p.y));

    glm::vec3 dv(0.0f, 1.0f / (PI * denominator), 0.0f);

    return {du, dv};
}

std::tuple<glm::vec3, glm::vec3> Sphere::getSurfaceDerivative(const glm::vec3 &point) const {
    float pi = std::numbers::pi;

    //movement around sphere related to U
    float xU = 2.0f * pi * point[2];
    float yU = 0.0f;
    float zU = -2.0f * pi * point[0];

    //radius at current height
    float radiusXZ = std::sqrt(point[0] * point[0] + point[2] * point[2]);

    //poles
    if (radiusXZ < 1e-6f) {
        return {glm::vec3(0.0f), glm::vec3(0.0f)};
    }

    //lattitude movement related to V
    float xV = -pi * point[1] * point[0]/radiusXZ;
    float yV = pi * radiusXZ;
    float zV = -pi * point[1] * point[2]/radiusXZ;

    glm::vec3 pU = glm::vec3(xU, yU, zU);
    glm::vec3 pV = glm::vec3(xV, yV, zV);

    return {pU, pV};
}

glm::vec3 Sphere::getNormalDifferential(const glm::vec3 &p,
                                        const glm::vec3 &normal,
                                        const glm::vec3 &dp) const {

    float radius = glm::length(p);

    if (radius < 1e-6f)
        return glm::vec3(0.0f);

    glm::vec3 n = glm::normalize(normal);

    // derivative of normalized sphere normal
    return (dp - n * glm::dot(n, dp)) / radius;
}
