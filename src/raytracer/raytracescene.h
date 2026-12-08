#pragma once

#include "camera/camera.h"
#include "primitives/primitive.h"
#include "utils/scenedata.h"
#include "utils/sceneparser.h"
#include <utils/imagereader.h>
#include <map>
#include <string>
#include <memory>
#include <vector>

// A class representing a scene to be ray-traced

// Feel free to make your own design choices for RayTraceScene, the functions
// below are all optional / for your convenience. You can either implement and
// use these getters, or make your own design. If you decide to make your own
// design, feel free to delete these as TAs won't rely on them to grade your
// assignments.
struct SceneObject {
        std::unique_ptr<Primitive> geometry;

        SceneMaterial material{};

        glm::mat4 objectToWorld{1.0f};
        glm::mat4 worldToObject{1.0f};
        glm::mat3 normalToworld{1.0f};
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

        const std::map<std::string, TextureImage>& getTextureTable() const;

    private:
        int m_width;
        int m_height;

        SceneGlobalData m_globalData;
        Camera m_camera;

        std::vector<SceneLightData> m_lights;
        std::vector<SceneObject> m_objects;

        std::map<std::string, TextureImage> m_textureTable;

        void loadTexture(const SceneFileMap& textureInfo);
};
