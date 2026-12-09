#pragma once
#include "solver.h"
#include <cstdint>
#include <string>

namespace wfc {

struct CityParams {
    float tileSize   = 1.0f;
    float minHeight  = 0.6f;   // BUILDING height range
    float maxHeight  = 1.6f;
    float towerMin   = 2.0f;   // TOWER height range
    float towerMax   = 4.0f;
    uint32_t seed    = 0;      // for per-tile variation (heights, textures)

    // Folder holding the facade/concrete textures. The scenefile reader resolves texture
    // paths relative to the scenefile's grandparent folder (scenefiles/ for
    // scenefiles/wfc/city.json), so this is relative to scenefiles/.
    std::string texturePath = "../building_tests/textures/";
};

// Writes a scenefile in the same JSON format.
// Returns false if the file couldn't be written.
bool exportScenefile(const Solver &solver, const Tileset &tiles,
                     const CityParams &params, const std::string &path);

} // namespace wfc
