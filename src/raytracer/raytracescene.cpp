#include "raytracescene.h"
#include "primitives/cone.h"

#include "primitives/cube.h"
#include "primitives/cylinder.h"
#include "primitives/sphere.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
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
    object.motionDelta = shape.primitive.motionDelta;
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

    // load color textures
    for (const SceneObject &object : m_objects) {
        loadTexture(object.material.textureMap);
    }

    // load bump maps
    for (const SceneObject &object : m_objects) {
        loadTexture(object.material.bumpMap);
    }

    SceneFileMap skyMap{};
    skyMap.isUsed = true;
    skyMap.filename = "sky_tests/textures/galaxy_sky.jpg";
    skyMap.repeatU = 1.0f;
    skyMap.repeatV = 1.0f;

    loadTexture(skyMap);
    initializeBVH();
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

const std::map<std::string, TextureImage> &
RayTraceScene::getTextureTable() const {
    return m_textureTable;
}
const std::vector<BVHNode> &RayTraceScene::getBVHNodes() const {
    return m_bvhNodes;
}

void RayTraceScene::loadTexture(const SceneFileMap &textureInfo) {
    // skips unused maps and images already loaded
    if (!textureInfo.isUsed ||
        m_textureTable.find(textureInfo.filename) != m_textureTable.end()) {
        return;
    }

    Image *img = loadImageFromFile(textureInfo.filename);

    if (!img) {
        throw std::runtime_error("Failed to load texture: " +
                                 textureInfo.filename);
    }

    TextureImage texture;
    texture.width = img->width;
    texture.height = img->height;

    // copy loaded pixels into the stored vector
    texture.data.assign(img->data, img->data + img->width * img->height);

    delete[] img->data;
    delete img;

    m_textureTable.insert({textureInfo.filename, texture});
}
void RayTraceScene::initializeBVH() {
    m_objectBounds.clear();
    m_bvhIndices.clear();
    m_bvhNodes.clear();

    for (const SceneObject &object : m_objects) {
        m_objectBounds.push_back(calculateObjectBounds(object));
    }
    m_bvhIndices.resize(m_objects.size());
    std::iota(m_bvhIndices.begin(), m_bvhIndices.end(), 0);

    if (!m_objects.empty()) {
        buildBVH(0, static_cast<int>(m_objects.size()));
    }
}
int RayTraceScene::buildBVH(int start, int end) {
    int nodeIndex = static_cast<int>(m_bvhNodes.size());
    m_bvhNodes.emplace_back();
    AABB bounds;
    for (int i = start; i < end; ++i) {
        int objectIndex = m_bvhIndices[i];
        bounds.expand(m_objectBounds[objectIndex]);
    }
    m_bvhNodes[nodeIndex].bounds = bounds;
    if (end - start == 1) {
        m_bvhNodes[nodeIndex].objectIndex = m_bvhIndices[start];

        return nodeIndex;
    }
    // longer axis
    glm::vec3 size = bounds.max - bounds.min;
    int axis = 0;
    if (size.y > size[axis])
        axis = 1;
    if (size.z > size[axis])
        axis = 2;
    std::sort(m_bvhIndices.begin() + start, m_bvhIndices.begin() + end,
              [&](int a, int b) {
                  return m_objectBounds[a].center()[axis] <
                         m_objectBounds[b].center()[axis];
              });
    int mid = start + (end - start) / 2;
    int left = buildBVH(start, mid);
    int right = buildBVH(mid, end);

    m_bvhNodes[nodeIndex].left = left;
    m_bvhNodes[nodeIndex].right = right;

    return nodeIndex;
}
bool AABB::intersect(const Ray &ray, float maxDistance) const {
    float tNear = 0.0f;
    float tFar = maxDistance;

    for (int axis = 0; axis < 3; ++axis) {
        float origin = ray.origin[axis];
        float direction = ray.direction[axis];

        if (direction == 0.0f) {
            if (origin < min[axis] || origin > max[axis])
                return false;

            continue;
        }

        float t0 = (min[axis] - origin) / direction;
        float t1 = (max[axis] - origin) / direction;

        if (t0 > t1)
            std::swap(t0, t1);

        tNear = std::max(tNear, t0);
        tFar = std::min(tFar, t1);

        if (tNear > tFar)
            return false;
    }

    return true;
}

AABB RayTraceScene::calculateObjectBounds(const SceneObject &object) const {

    AABB bounds;
    for (int x = -1; x <= 1; x += 2) {
        for (int y = -1; y <= 1; y += 2) {
            for (int z = -1; z <= 1; z += 2) {
                glm::vec3 corner(0.5f * x, 0.5f * y, 0.5f * z);
                glm::vec3 worldCorner =
                    glm::vec3(object.objectToWorld * glm::vec4(corner, 1.0f));
                bounds.expand(worldCorner);
            }
        }
    }
    // motion blur final pos (we need to bound here too)
    glm::vec3 endMin = bounds.min + object.motionDelta;
    glm::vec3 endMax = bounds.max + object.motionDelta;
    bounds.expand(endMin);
    bounds.expand(endMax);

    return bounds;
}
