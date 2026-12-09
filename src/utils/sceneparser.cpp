#include "sceneparser.h"
#include "scenefilereader.h"
#include <glm/gtx/transform.hpp>

#include <chrono>
#include <iostream>

// code here is completely ripped from my own lab 3

bool SceneParser::parse(std::string filepath, RenderData &renderData) {
    ScenefileReader fileReader = ScenefileReader(filepath);
    bool success = fileReader.readJSON();
    if (!success) {
        return false;
    }

    // Task 10: populate renderData with global data, lights, and camera data

    renderData.globalData = fileReader.getGlobalData();
    renderData.cameraData = fileReader.getCameraData();

    //          This will involve traversing the scene graph, and we recommend
    //          you create a helper function to do so!
    SceneNode *rootNode = fileReader.getRootNode();

    glm::mat4 identity(1.0f);
    DFSGraphTraverse(rootNode, identity, renderData);

    return true;
}

// we need to actually traverse nodes so pointer (mostly cause SceneNode is
// already stored as one), render data is a reference in order to access its
// values, then ctm can be value type
void SceneParser::DFSGraphTraverse(SceneNode *node, glm::mat4 ctm,
                                   RenderData &renderData) {
    auto curr_ctm = ctm;

    for (SceneTransformation *transformation : node->transformations) {
        switch (transformation->type) {
        case TransformationType::TRANSFORMATION_TRANSLATE:
            curr_ctm = curr_ctm * glm::translate(transformation->translate);
            break;
        case TransformationType::TRANSFORMATION_SCALE:
            curr_ctm = curr_ctm * glm::scale(transformation->scale);
            break;
        case TransformationType::TRANSFORMATION_ROTATE:
            curr_ctm *=
                glm::rotate(transformation->angle, transformation->rotate);
            break;
        case TransformationType::TRANSFORMATION_MATRIX:
            curr_ctm = curr_ctm * transformation->matrix;
            break;
        }
    }
    // instructions: For each primitive you encounter, create a RenderShapeData
    // with that primitive and its CTM, then append it to renderData.shapes.
    for (ScenePrimitive *primitive : node->primitives) {
        RenderShapeData shape;
        shape.primitive = *primitive;
        shape.ctm = curr_ctm;
        renderData.shapes.push_back(shape);
    }

    // copy paste again from instructions: For each light you encounter,
    // construct a SceneLightData and append it to renderData.lights. Light
    // positions should be transformed as points, and directions should be
    // transformed as vectors, both into world space.
    for (SceneLight *light : node->lights) {
        SceneLightData sceneLightData{};
        sceneLightData.id = light->id;
        sceneLightData.type = light->type;
        sceneLightData.color = light->color;
        sceneLightData.function = light->function;
        sceneLightData.penumbra = light->penumbra;
        sceneLightData.angle = light->angle;
        sceneLightData.width = light->width;
        sceneLightData.height = light->height;

        //  more instructions for ref: Light positions should be transformed as
        //  points, and directions should be transformed as vectors, both into
        //  world space. directions for the rest?
        if (light->type == LightType::LIGHT_POINT ||
            light->type == LightType::LIGHT_SPOT) {
            glm::vec4 position(0, 0, 0, 1.0f);
            sceneLightData.pos = curr_ctm * position;
        }

        if (light->type == LightType::LIGHT_DIRECTIONAL ||
            light->type == LightType::LIGHT_SPOT) {
            glm::vec4 direction = light->dir;
            direction.w = 0.0f;
            sceneLightData.dir = curr_ctm * direction;
        }
        if (light->type == LightType::LIGHT_AREA) {
            sceneLightData.usteps  = light->usteps;
            sceneLightData.vsteps  = light->vsteps;
            sceneLightData.samples = light->usteps * light->vsteps;
            sceneLightData.jitter  = light->jitter;
            sceneLightData.corner  = curr_ctm * glm::vec4(0.f, 0.f, 0.f, 1.f);
            sceneLightData.uvec    = curr_ctm * glm::vec4(glm::vec3(light->uvec), 0.f) / float(light->usteps);
            sceneLightData.vvec    = curr_ctm * glm::vec4(glm::vec3(light->vvec), 0.f) / float(light->vsteps);
            sceneLightData.pos     = sceneLightData.corner
                                 + 0.5f * (sceneLightData.uvec * float(light->usteps) + sceneLightData.vvec * float(light->vsteps));
        }
        renderData.lights.push_back(sceneLightData);
    }

    for (SceneNode *child_node : node->children) {
        DFSGraphTraverse(child_node, curr_ctm, renderData);
    }
}
