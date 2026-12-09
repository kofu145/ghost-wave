#include "raytracer.h"
#include "raytracer/hit.h"
#include "raytracer/ray.h"
#include "raytracer/jitter.h"
#include "raytracescene.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

RayTracer::RayTracer(Config config) : m_config(config) {}

void RayTracer::render(RGBA *imageData, const RayTraceScene &scene) {
    if (!imageData || scene.width() <= 0 || scene.height() <= 0)
        return;

    const CameraFrame frame = makeCameraFrame(scene);

    for (int row = 0; row < frame.height; ++row) {
        for (int col = 0; col < frame.width; ++col) {

            Jitter jitter = Jitter::random(uint32_t(row * frame.width + col));
            glm::vec3 color = renderPixel(row, col, frame, scene, jitter);

            imageData[row * frame.width + col] = toRGBA(color);
        }
    }
}

glm::vec3 RayTracer::renderPixel(int row, int col, const CameraFrame &frame,
                                 const RayTraceScene &scene, Jitter &jitter) const {

    Ray ray = generatePrimaryRay(frame, col + 0.5f, row + 0.5f);

    if (m_config.onlyRenderNormals) {
        WorldHit hit = traceRay(ray, scene);

        return hit.hit ? (hit.normal + glm::vec3(1.0f)) * 0.5f
                       : glm::vec3(0.0f);
    }

    return traceColor(ray, scene, 0, jitter);
}

glm::vec3 RayTracer::traceColor(const Ray &ray, const RayTraceScene &scene,
                                int depth, Jitter &jitter) const {

    WorldHit hit = traceRay(ray, scene);

    if (!hit.hit)
        return glm::vec3(0.0f);

    glm::vec3 color = shade(hit, ray, scene, jitter);
    color += reflectionContribution(hit, ray, scene, depth, jitter);

    return color;
}

RGBA RayTracer::toRGBA(glm::vec3 color) const {
    color = glm::clamp(color, glm::vec3(0.0f), glm::vec3(1.0f));

    return RGBA{static_cast<std::uint8_t>(color.r * 255.0f),
                static_cast<std::uint8_t>(color.g * 255.0f),
                static_cast<std::uint8_t>(color.b * 255.0f), 255};
}

RayTracer::CameraFrame
RayTracer::makeCameraFrame(const RayTraceScene &scene) const {
    const Camera &camera = scene.getCamera();
    const glm::mat4 inverseView = camera.getInverseViewMatrix();
    const float planeHeight = 2.0f * std::tan(camera.getHeightAngle() / 2.0f);
    return CameraFrame{inverseView,
                       glm::vec3(inverseView * glm::vec4(0, 0, 0, 1)),
                       camera.getAspectRatio() * planeHeight,
                       planeHeight,
                       scene.width(),
                       scene.height()};
}

Ray RayTracer::generatePrimaryRay(const CameraFrame &frame, float pixelX,
                                  float pixelY) const {

    float x = frame.planeWidth * (pixelX / frame.width - 0.5f);
    float y = frame.planeHeight * (0.5f - pixelY / frame.height);

    glm::vec3 directionCamera(x, y, -1.0f);
    glm::vec3 directionWorld = glm::normalize(
        glm::vec3(frame.inverseView * glm::vec4(directionCamera, 0.0f)));
    return Ray{frame.origin, directionWorld};
}

WorldHit RayTracer::traceRay(const Ray &ray, const RayTraceScene &scene,
                             float maxDistance) const {

    WorldHit closest{};
    closest.hit = false;
    closest.t = maxDistance;

    for (const SceneObject &object : scene.getObjects()) {
        intersectObject(ray, object, closest);
    }
    return closest;
}

void RayTracer::intersectObject(const Ray &ray, const SceneObject &object,
                                WorldHit &closest) const {

    if (!object.geometry)
        return;

    Ray localRay{
        glm::vec3(object.worldToObject * glm::vec4(ray.origin, 1.0f)),

        glm::vec3(object.worldToObject * glm::vec4(ray.direction, 0.0f))};

    Hit localHit = object.geometry->intersect(localRay);

    if (!localHit.hit || !std::isfinite(localHit.t) || localHit.t <= 0.0f ||
        localHit.t >= closest.t) {
        return;
    }

    closest.hit = true;
    closest.t = localHit.t;

    closest.position = ray.origin + localHit.t * ray.direction;

    closest.normal = glm::normalize(object.normalToworld * localHit.normal);

    closest.material = &object.material;

    // obj space info retained here - for bump mapping/texture mapping!
    closest.localPosition = localRay.origin + localHit.t * localRay.direction;

    closest.localNormal = localHit.normal;
    closest.object = &object;

    // TODO: UV mappinhg
    closest.uv = object.geometry->getUV(closest.localPosition);
}

glm::vec3 sampleBilinear(const TextureImage* texture, float u, float v, float repeatU, float repeatV) {
    //original x,y
    float fracX = u*repeatU*texture->width;
    float fracY = (1-v) * repeatV*texture->height;

    //left and right col of x,y
    int colL = std::floor(fracX -0.5);
    int colR = colL + 1;

    //top, bottom rows of x,y
    int rowT = std::floor(fracY -0.5);
    int rowB = rowT + 1;

    float tx = fracX - (colL+0.5f);
    float ty = fracY-(rowT+0.5f);

    int width = texture->width;
    int height = texture->height;

    //wrap textures
    colL = (colL % width + width) % width;
    colR = (colR % width + width) % width;
    rowT = (rowT % height + height) % height;
    rowB = (rowB % height + height) % height;

    RGBA topLeftColor = texture->data[rowT*texture->width + colL];
    RGBA topRightColor = texture->data[rowT*texture->width+colR];
    glm::vec3 tLeft = glm::vec3(topLeftColor.r, topLeftColor.g, topLeftColor.b);
    glm::vec3 tRight = glm::vec3(topRightColor.r, topRightColor.g, topRightColor.b);

    glm::vec3 p1 = (1 - tx) * tLeft + tx*tRight;

    RGBA bottomLeftColor = texture->data[rowB*texture->width + colL];
    RGBA bottomRightColor = texture->data[rowB*texture->width + colR];

    glm::vec3 bLeft = glm::vec3(bottomLeftColor.r, bottomLeftColor.g, bottomLeftColor.b);
    glm::vec3 bRight = glm::vec3(bottomRightColor.r, bottomRightColor.g, bottomRightColor.b);

    glm::vec3 p2 = (1-tx)*bLeft + tx*bRight;

    glm::vec3 p = (1-ty)*p1 + ty*p2;

    return p;
}

float sampleHeight(const TextureImage* texture, float u, float v, float repeatU, float repeatV) {
    glm::vec3 color = sampleBilinear(texture, u, v, repeatU, repeatV);
    return color.r/255.0f;
}


namespace {
struct LightSample {
        glm::vec3 direction{0.0f};
        glm::vec3 color{0.0f};

        float attenuation = 1.0f;
        bool valid = false;
};

float distanceAttenuation(const SceneLightData &light, float distance) {

    const glm::vec3 coefficients = light.function;

    float denominator = coefficients.x + coefficients.y * distance +
                        coefficients.z * distance * distance;

    return denominator > 0.0f ? std::min(1.0f, 1.0f / denominator) : 1.0f;
}

float spotlightFalloff(const SceneLightData &light, const glm::vec3 &toLight) {

    glm::vec3 axis = glm::vec3(light.dir);

    if (glm::length(axis) <= 1e-8f)
        return 0.0f;

    float cosine = glm::dot(glm::normalize(axis), -toLight);
    float angle = std::acos(glm::clamp(cosine, -1.0f, 1.0f));
    float outer = light.angle;
    float inner = std::max(0.0f, outer - light.penumbra);

    if (angle >= outer)
        return 0.0f;
    if (angle <= inner)
        return 1.0f;
    float t = (angle - inner) / (outer - inner);

    return 1.0f - 3.0f * t * t + 2.0f * t * t * t;
}

LightSample sampleLightPoint(const SceneLightData &light, const glm::vec3 &position,
                             const glm::vec3 &lightPoint) {
    LightSample sample;
    sample.color = glm::vec3(light.color);
    glm::vec3 toLight = lightPoint - position;
    float distance = glm::length(toLight);
    if (distance <= 1e-8f) return sample;
    sample.direction = toLight / distance;
    sample.attenuation = distanceAttenuation(light, distance);
    sample.valid = sample.attenuation > 0.0f;
    return sample;
}

LightSample sampleLight(const SceneLightData &light,
                        const glm::vec3 &position) {

    LightSample sample;
    sample.color = glm::vec3(light.color);

    switch (light.type) {

    case LightType::LIGHT_DIRECTIONAL: {
        glm::vec3 direction = -glm::vec3(light.dir);

        if (glm::length(direction) <= 1e-8f)
            return sample;

        sample.direction = glm::normalize(direction);
        break;
    }

    case LightType::LIGHT_POINT:
    case LightType::LIGHT_SPOT: {
        glm::vec3 toLight = glm::vec3(light.pos) - position;

        float distance = glm::length(toLight);

        if (distance <= 1e-8f)
            return sample;

        sample.direction = toLight / distance;
        sample.attenuation = distanceAttenuation(light, distance);
        if (light.type == LightType::LIGHT_SPOT) {
            sample.attenuation *= spotlightFalloff(light, sample.direction);
        }
        break;
    }
    case LightType::LIGHT_AREA:
        return sampleLightPoint(light, position, glm::vec3(light.pos));

    default:
        return sample;
    }

    sample.valid = sample.attenuation > 0.0f;

    return sample;
}

glm::vec3 pointOnLight(const SceneLightData &light, int u, int v, float ju = 0.5f, float jv = 0.5f) {
    return glm::vec3(light.corner + light.uvec * (float(u) + ju) + light.vvec * (float(v) + jv));
}

glm::vec3 jitteredPointOnLight(const SceneLightData &light, int u, int v, Jitter &jitter) {
    if (!light.jitter) return pointOnLight(light, u, v);
    float ju = jitter.next();   // u first...
    float jv = jitter.next();   // ...then v
    return pointOnLight(light, u, v, ju, jv);
}

glm::vec3 phongContribution(const SceneMaterial &material,
                            const SceneGlobalData &global,
                            const glm::vec3 &normal,
                            const glm::vec3 &viewDirection,
                            const LightSample &light,
                            const glm::vec3 &diffuseColor) {

    // diffuse
    float diffuseFactor = std::max(0.0f, glm::dot(normal, light.direction));

    glm::vec3 diffuse =
        global.kd * diffuseColor * diffuseFactor;

    // specular
    glm::vec3 reflectedLight = glm::reflect(-light.direction, normal);

    float specularCosine = glm::dot(viewDirection, reflectedLight);
    float specularFactor =
        specularCosine > 0.0f
            ? std::pow(specularCosine, std::max(0.0f, material.shininess))
            : 0.0f;

    glm::vec3 specular =
        global.ks * glm::vec3(material.cSpecular) * specularFactor;

    return light.attenuation * light.color * (diffuse + specular);
}

glm::vec3 areaPhong(const SceneLightData &light, const SceneMaterial &material,
                    const SceneGlobalData &global, const glm::vec3 &position,
                    const glm::vec3 &normal, const glm::vec3 &viewDirection,
                    const glm::vec3 &diffuseColor, Jitter &jitter) {
    glm::vec3 sum(0.0f);
    for (int v = 0; v < light.vsteps; v++) {
        for (int u = 0; u < light.usteps; u++) {
            LightSample s = sampleLightPoint(light, position, jitteredPointOnLight(light, u, v, jitter));
            if (!s.valid || glm::dot(normal, s.direction) <= 0.0f) continue;   // back-facing sample adds 0
            sum += phongContribution(material, global, normal, viewDirection, s, diffuseColor);
        }
    }
    return sum / float(light.samples);
}

} // namespace

glm::vec3 RayTracer::shade(const WorldHit &hit, const Ray &ray,
                           const RayTraceScene &scene, Jitter &jitter) const {

    const SceneMaterial &material = *hit.material;
    const SceneGlobalData &global = scene.getGlobalData();

    glm::vec3 normal = hit.normal;

    if (glm::dot(normal, ray.direction) > 0.0f)
        normal = -normal;

    glm::vec3 viewDirection = -glm::normalize(ray.direction);

    // ambient!!
    glm::vec3 color = global.ka * glm::vec3(material.cAmbient);

    // TODO: tex map & bump map probably here?
    float u = hit.uv.x;
    float v = hit.uv.y;

    auto [pU, pV] = hit.object->geometry->getSurfaceDerivative(hit.localPosition);

    if (m_config.enableParallax && material.bumpMap.isUsed) {
        glm::vec3 surfaceCross = glm::cross(pU,pV);
        float normLength = glm::length(surfaceCross);

        if (normLength  >1e-6) {
            //unit surface axes
            glm::vec3 tangent = glm::normalize(pU);
            glm::vec3 surfaceNormal = surfaceCross/normLength;

            glm::vec3 bitangent =glm::normalize(pV);

            //obj space to tangent space matrix
            glm::mat3 TBN = glm::transpose(glm::mat3(tangent,bitangent,surfaceNormal));

            //obj space to math surface axes
            glm::vec3 viewDirObj = glm::normalize(glm::vec3(hit.object->worldToObject * glm::vec4(viewDirection, 0.0f)));

            glm::vec3 viewDir = TBN * viewDirObj;

            const TextureImage* parallaxTexture = &scene.getTextureTable().at(material.bumpMap.filename);

            float height = sampleHeight(parallaxTexture, u, v, material.bumpMap.repeatU, material.bumpMap.repeatV);

            float depth = 1.0f - height;

            float heightScale = 0.04f;

            if (std::abs(viewDir[2]) > 1e-4f) {
                //offset from LearnOpenGL
                glm::vec2 offset = glm::vec2(viewDir[0], viewDir[1])/viewDir[2] * (depth * heightScale);

                //offset uv coords for color and bump sampling
                u -= offset[0]/glm::length(pU);
                v -= offset.y/glm::length(pV);
            }
        }
    }

    //default to material diffuse
    glm::vec3 diffuseColor = glm::vec3(material.cDiffuse);

    if (m_config.enableTextureMap && material.textureMap.isUsed) {
        const TextureImage* texture = &scene.getTextureTable().at(material.textureMap.filename);

        float repeatU = material.textureMap.repeatU;
        float repeatV = material.textureMap.repeatV;

        //sample texture and convert color to [0,1]
        glm::vec3 textureColor = sampleBilinear(texture, u, v, repeatU, repeatV)/255.0f;

        diffuseColor = (1-material.blend)*diffuseColor + material.blend*textureColor;
    }
    glm::vec3 phongNormal = normal;
    if (material.bumpMap.isUsed) {
        const TextureImage* bumpTexture = &scene.getTextureTable().at(material.bumpMap.filename);

        float repeatU = material.bumpMap.repeatU;
        float repeatV = material.bumpMap.repeatV;

        float height = sampleHeight(bumpTexture, u, v, repeatU, repeatV);

        //UV step to bump texel
        float deltaU = 1.0/(bumpTexture->width * repeatU);
        float deltaV = 1.0/(bumpTexture->height * repeatV);

        float nextHeightU = sampleHeight(bumpTexture, u+deltaU, v, repeatU, repeatV);
        float nextHeightV = sampleHeight(bumpTexture, u, v+deltaV, repeatU, repeatV);

        //estimate height slopes using nearby samples
        float fU = (nextHeightU - height)/deltaU;
        float fV = (nextHeightV - height)/deltaV;

        glm::vec3 objN = glm::cross(pU, pV);
        float lengthN = glm::length(objN);

        if (lengthN > 1e-6f) {
            //normal perturbed terms
            glm::vec3 perturbedU = fU * glm::cross(objN, pV)/lengthN;
            glm::vec3 perturbedV = fV * glm::cross(pU, objN)/lengthN;
            glm::vec3 bumpedObj = objN + perturbedU + perturbedV;

            //transform bumped normal to world space for phong
            glm::vec3 bumpedWorld =hit.object->normalToworld * bumpedObj;

            phongNormal = glm::normalize(bumpedWorld);

            if (glm::dot(hit.normal, ray.direction) > 0.0f) {
                phongNormal = -phongNormal;
            }

        }
    }

    for (const SceneLightData &light : scene.getLights()) {
        LightSample sample = sampleLight(light, hit.position);
        if (!sample.valid) continue;

        bool isArea = light.type == LightType::LIGHT_AREA;
        if (!isArea && glm::dot(phongNormal, sample.direction) <= 0.0f) continue;   // area lights check per sample

        float visibility = intensityAt(hit, normal, sample.direction, light, scene, jitter);
        if (visibility <= 0.0f) continue;

        glm::vec3 direct = isArea
                               ? areaPhong(light, material, global, hit.position, phongNormal, viewDirection, diffuseColor, jitter)
                               : phongContribution(material, global, phongNormal, viewDirection, sample, diffuseColor);
        color += visibility * direct;
    }

    return color;
}

bool RayTracer::isShadowed(const WorldHit &hit, const glm::vec3 &normal,
                           const glm::vec3 &lightDirection,
                           const SceneLightData &light,
                           const RayTraceScene &scene) const {

    // epsilon offset for acne fix
    glm::vec3 origin = hit.position + rayEpsilon * normal;

    glm::vec3 direction = lightDirection;

    float maxDistance = std::numeric_limits<float>::infinity();

    if (light.type == LightType::LIGHT_POINT ||
        light.type == LightType::LIGHT_SPOT) {
        glm::vec3 toLight = glm::vec3(light.pos) - origin;
        maxDistance = glm::length(toLight);
        if (maxDistance <= 1e-8f)
            return false;
        direction = toLight / maxDistance;
    }

    Ray shadowRay{origin, direction};

    return traceRay(shadowRay, scene, maxDistance).hit;
}

glm::vec3 RayTracer::reflectionContribution(const WorldHit &hit, const Ray &ray,
                                            const RayTraceScene &scene,
                                            int depth, Jitter &jitter) const {

    if (!m_config.enableReflection || depth >= m_config.maxRecursiveDepth) {
        return glm::vec3(0.0f);
    }

    glm::vec3 weight =
        scene.getGlobalData().ks * glm::vec3(hit.material->cReflective);
    if (glm::dot(weight, weight) <= 0.0f)
        return glm::vec3(0.0f);

    // R = D - 2(D dot N)N
    glm::vec3 direction =
        glm::normalize(glm::reflect(ray.direction, hit.normal));

    // offset is towards the side that the reflected ray
    // is travelling into
    glm::vec3 offsetNormal =
        glm::dot(direction, hit.normal) >= 0.0f ? hit.normal : -hit.normal;

    Ray reflectedRay{hit.position + rayEpsilon * offsetNormal, direction};
    return weight * traceColor(reflectedRay, scene, depth + 1, jitter);
}

bool RayTracer::isOccludedTowards(const WorldHit &hit, const glm::vec3 &normal,
                                  const glm::vec3 &target, const RayTraceScene &scene) const {
    glm::vec3 origin = hit.position + rayEpsilon * normal;
    glm::vec3 toTarget = target - origin;
    float maxDistance = glm::length(toTarget);
    if (maxDistance <= 1e-8f) return false;
    return traceRay(Ray{origin, toTarget / maxDistance}, scene, maxDistance).hit;
}

float RayTracer::intensityAt(const WorldHit &hit, const glm::vec3 &normal, const glm::vec3 &lightDirection,
                             const SceneLightData &light, const RayTraceScene &scene, Jitter &jitter) const {
    if (!m_config.enableShadow) return 1.0f;
    if (light.type != LightType::LIGHT_AREA)
        return isShadowed(hit, normal, lightDirection, light, scene) ? 0.0f : 1.0f;

    int visible = 0;
    for (int v = 0; v < light.vsteps; v++)
        for (int u = 0; u < light.usteps; u++)
            if (!isOccludedTowards(hit, normal, jitteredPointOnLight(light, u, v, jitter), scene))
                visible++;
    return float(visible) / float(light.samples);
}
