#include "camera.h"
#include "glm/detail/qualifier.hpp"
#include "glm/exponential.hpp"
#include "glm/ext/quaternion_geometric.hpp"
#include "glm/fwd.hpp"
#include "glm/geometric.hpp"
#include "utils/scenedata.h"
#include <glm/trigonometric.hpp>
#include <stdexcept>

Camera::Camera(const SceneCameraData &data, int width, int height)
    : m_aspectRatio(static_cast<float>(width) / height),
      m_heightAngle(data.heightAngle), m_focalLength(data.focalLength),
      m_aperture(data.aperture) {

    // view matrix first?
    // w = -normalize(look) back
    // v = normalize(up-up(up dot product w/ w)w) up
    // u = v * w (not mult, cross rpoduct!!) right

    glm::vec3 w = -glm::normalize(data.look);
    glm::vec3 v = glm::normalize(glm::vec3(data.up) -
                                 glm::dot(glm::vec3(data.up), w) * w);
    glm::vec3 u = glm::cross(v, w); //* w;

    // view matrix is rot * trans order
    /*
     * outline for my own reference:
     * [ux, uy, uz, 0]
     * [vx, vy, vz, 0]
     * [wx, wy, wz, 0]
     * [0, 0, 0, 1]
     *
     * [1, 0, 0, =px]
     * [0, 1, 0, -py]
     * [0, 0, 1, -pz]
     * [0, 0, 0, 1]
     * */

    auto rot_matrix = glm::mat4(u[0], v[0], w[0], 0, u[1], v[1], w[1], 0, u[2],
                                v[2], w[2], 0, 0, 0, 0, 1);

    auto trans_matrix = glm::mat4(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0,
                                  -data.pos[0], -data.pos[1], -data.pos[2], 1);

    m_viewMatrix = rot_matrix * trans_matrix;
    m_inverseViewMatrix = glm::inverse(m_viewMatrix);
}

glm::mat4 Camera::getViewMatrix() const { return m_viewMatrix; }
glm::mat4 Camera::getInverseViewMatrix() const { return m_inverseViewMatrix; }

// keeping todos to adjust
float Camera::getAspectRatio() const {
    // Optional TODO: implement the getter or make your own design
    return m_aspectRatio;
}

float Camera::getHeightAngle() const {
    // Optional TODO: implement the getter or make your own design
    return m_heightAngle;
}

float Camera::getFocalLength() const {
    // Optional TODO: implement the getter or make your own design
    return m_focalLength;
}

float Camera::getAperture() const {
    // Optional TODO: implement the getter or make your own design
    return m_aperture;
}
