#include "raytracescene.h"
#include "primitives/cone.h"

#include "primitives/cube.h"
#include "primitives/cylinder.h"
#include "primitives/sphere.h"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace {

std::unique_ptr<Primitive> makePrimitive(PrimitiveType type) {
    switch (type) {
    case PrimitiveType::PRIMITIVE_SPHERE:
        return std::make_unique<Sphere>();

    case PrimitiveType::PRIMITIVE_CUBE:
        return std::make_unique<Cube>();

    case PrimitiveType::PRIMITIVE_CYLINDER:
        return std::make_unique<Cylinder>();

    case PrimitiveType::PRIMITIVE_CONE:
        return std::make_unique<Cone>();

    default:
        throw std::runtime_error("Unsupported primitive in baseline renderer");
    }
}

SceneObject makeSceneObject(const RenderShapeData &shape) {
    SceneObject object{};

    object.geometry = makePrimitive(shape.primitive.type);
    object.material = shape.primitive.material;

    object.objectToWorld = shape.ctm;

    float determinant = glm::determinant(shape.ctm);

    if (!std::isfinite(determinant) || determinant == 0.0f)
        throw std::runtime_error("Primitive has a non-invertible CTM");

    object.worldToObject = glm::inverse(shape.ctm);
    object.normalToworld = glm::transpose(glm::mat3(object.worldToObject));

    return object;
}

} // namespace

RayTraceScene::RayTraceScene(int width, int height, const RenderData &metaData)
    : m_width(width), m_height(height), m_globalData(metaData.globalData),
      m_camera(metaData.cameraData, width, height), m_lights(metaData.lights) {

    m_objects.reserve(metaData.shapes.size());

    for (const RenderShapeData &shape : metaData.shapes) {
        m_objects.push_back(makeSceneObject(shape));
    }
}

const int &RayTraceScene::width() const { return m_width; }
const int &RayTraceScene::height() const { return m_height; }
const SceneGlobalData &RayTraceScene::getGlobalData() const {
    return m_globalData;
}

const Camera &RayTraceScene::getCamera() const { return m_camera; }

const std::vector<SceneLightData> &RayTraceScene::getLights() const {
    return m_lights;
}

const std::vector<SceneObject> &RayTraceScene::getObjects() const {
    return m_objects;
}
