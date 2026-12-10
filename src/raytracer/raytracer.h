#pragma once

#include "raytracer/jitter.h"
#include "utils/ini_utils.h"
#include "utils/rgba.h"
#include <glm/glm.hpp>
#include <limits>

#define RAY_TRACE_MAX_DEPTH 4
#define RAY_TRACE_DEFAULT_SPP 64

// A forward declaration for the RaytraceScene class
class RayTraceScene;
struct SceneObject;
struct SceneLightData;
struct Ray;
struct WorldHit;

// A class representing a ray-tracer

class RayTracer {
    public:
        struct Config {
                bool enableShadow = false;
                bool enableReflection = false;
                bool enableRefraction = false;
                bool enableTextureMap = false;
                TextureFilterType textureFilterType =
                    TextureFilterType::Nearest;
                bool enableParallelism = false;
                bool enableSuperSample = false;
                bool enableAcceleration = false;
                bool enableDepthOfField = false;
                int maxRecursiveDepth = RAY_TRACE_MAX_DEPTH;
                int samplesPerPixel = RAY_TRACE_DEFAULT_SPP;
                SuperSamplerPattern superSamplerPattern =
                    SuperSamplerPattern::Grid;
                bool onlyRenderNormals = false;
                bool enableMotionBlur = false;
                bool enableMipMapping = false;
                bool enableParallax = false;
                bool enableHDR = false;
                bool enableGammaCorrection = false;
                bool enableSkybox = false;
                float exposure = 1.0f;
                float intensity = 1.0f;
        };
        RayTracer(Config config);

        // Renders the scene synchronously.
        // The ray-tracer will render the scene and fill imageData in-place.
        // @param imageData The pointer to the imageData to be filled.
        // @param scene The scene to be rendered.
        void render(RGBA *imageData, const RayTraceScene &scene);

    private:
        const Config m_config;

        static constexpr float rayEpsilon = 0.001f;
        struct CameraFrame {
                glm::mat4 inverseView;
                glm::vec3 origin;
                float planeWidth;
                float planeHeight;
                int width;
                int height;
                float focusDistance;
                float lensRadius;
        };

        CameraFrame makeCameraFrame(const RayTraceScene &scene) const;

        Ray generatePrimaryRay(const CameraFrame &frame, float pixelX,
                               float pixelY, int sampleIndex) const;

        glm::vec3 renderPixel(int row, int col, const CameraFrame &frame,
                              const RayTraceScene &scene, Jitter &jitter) const;

        glm::vec3 traceColor(const Ray &ray, const RayTraceScene &scene,
                             int depth, Jitter &jitter) const;

        RGBA toRGBA(glm::vec3 color) const;

        WorldHit traceRay(
            const Ray &ray, const RayTraceScene &scene,
            float maxDistance = std::numeric_limits<float>::infinity()) const;

        void intersectObject(const Ray &ray, const SceneObject &object,
                             WorldHit &closest) const;

        // lighting methods
        glm::vec3 shade(const WorldHit &hit, const Ray &ray,
                        const RayTraceScene &scene, Jitter &jitter) const;

        bool isShadowed(const WorldHit &hit, const glm::vec3 &normal,
                        const glm::vec3 &lightDirection,
                        const SceneLightData &light, const RayTraceScene &scene,
                        float rayTime) const;

        glm::vec3 reflectionContribution(const WorldHit &hit, const Ray &ray,
                                         const RayTraceScene &scene, int depth,
                                         Jitter &jitter) const;

        // Shadow ray from the hit (offset along normal) to a specific point.
        bool isOccludedTowards(const WorldHit &hit, const glm::vec3 &normal,
                               const glm::vec3 &target,
                               const RayTraceScene &scene, float rayTime) const;

        // Fraction of the light reaching the hit: 0/1 for
        // point/spot/directional, visible cells / total for area.
        float intensityAt(const WorldHit &hit, const glm::vec3 &normal,
                          const glm::vec3 &lightDirection,
                          const SceneLightData &light,
                          const RayTraceScene &scene, Jitter &jitter,
                          float rayTime) const;

        glm::vec3 sampleSky(const Ray &ray, const RayTraceScene &scene) const;
};
