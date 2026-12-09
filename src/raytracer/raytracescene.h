#pragma once

#include "camera/camera.h"
#include "primitives/primitive.h"
#include "raytracer/ray.h"
#include "utils/scenedata.h"
#include "utils/sceneparser.h"
#include <map>
#include <memory>
#include <string>
#include <utils/imagereader.h>
#include <vector>

// A class representing a scene to be ray-traced

// Feel free to make your own design choices for RayTraceScene, the functions
// below are all optional / for your convenience. You can either implement and
// use these getters, or make your own design. If you decide to make your own
// design, feel free to delete these as TAs won't rely on them to grade your
// assignments.
struct AABB {
        glm::vec3 min{std::numeric_limits<float>::infinity()};
        glm::vec3 max{-std::numeric_limits<float>::infinity()};

        bool intersect(const Ray &ray, float maxDistance) const;

        void expand(const glm::vec3 &point) {
            min = glm::min(min, point);
            max = glm::max(max, point);
        }

        void expand(const AABB &other) {
            expand(other.min);
            expand(other.max);
        }

        glm::vec3 center() const { return (min + max) * 0.5f; }
};

struct BVHNode {
        AABB bounds;

        int left = -1;
        int right = -1;

        int objectIndex = -1;

        bool isLeaf() const { return objectIndex >= 0; }
};

struct SceneObject {
        std::unique_ptr<Primitive> geometry;

        SceneMaterial material{};

        glm::mat4 objectToWorld{1.0f};
        glm::mat4 worldToObject{1.0f};
        glm::mat3 normalToworld{1.0f};
        glm::vec3 motionDelta{0.0f};
};

class RayTraceScene {
    public:
        RayTraceScene(int width, int height, const RenderData &metaData);

        const int &width() const;
        const int &height() const;

        const SceneGlobalData &getGlobalData() const;
        const Camera &getCamera() const;

        const std::vector<SceneLightData> &getLights() const;
        const std::vector<SceneObject> &getObjects() const;

        const std::map<std::string, TextureImage> &getTextureTable() const;
        const std::vector<BVHNode> &getBVHNodes() const;

    private:
        int m_width;
        int m_height;

        SceneGlobalData m_globalData;
        Camera m_camera;

        std::vector<SceneLightData> m_lights;
        std::vector<SceneObject> m_objects;

        std::map<std::string, TextureImage> m_textureTable;

        void loadTexture(const SceneFileMap &textureInfo);
        std::vector<AABB> m_objectBounds;
        std::vector<int> m_bvhIndices;
        std::vector<BVHNode> m_bvhNodes;

        void initializeBVH();

        AABB calculateObjectBounds(const SceneObject &object) const;

        int buildBVH(int start, int end);
};
