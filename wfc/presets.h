#pragma once
#include "solver.h"
#include <string>
#include <vector>

// Named configurations for --wfc, used to build the WFC test cases.
//
//   default        city tileset, no constraints
//   ringroad       city tileset; a road runs around the whole perimeter, none leave the map
//   plaza          city tileset; the center cell is forced to be a plaza
//   loops          corners + straights only, no road exits: every road forms a closed loop
//                  (impossible on grids with an odd number of cells -> tests failure reporting)
//   contradiction  crossroads + dead ends only, no road exits: locally fine, globally
//                  hard, so most seeds hit contradictions and restart before succeeding

namespace wfc {

const std::vector<std::string> &presetNames();
bool isPreset(const std::string &name);

// Tileset to use for this preset (call before constructing the Solver).
Tileset makePresetTileset(const std::string &name);

// Constraints for this preset (call after constructing the Solver, before run()).
void applyPresetConstraints(const std::string &name, const Tileset &tiles, Solver &solver);

} // namespace wfc
