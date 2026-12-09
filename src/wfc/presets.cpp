#include "presets.h"
#include <algorithm>

namespace wfc {

const std::vector<std::string> &presetNames() {
    static const std::vector<std::string> names = { "default", "ringroad", "plaza", "loops", "contradiction" };
    return names;
}

bool isPreset(const std::string &name) {
    const auto &n = presetNames();
    return std::find(n.begin(), n.end(), name) != n.end();
}

template <typename Pred>
static TileMask tilesWhere(const Tileset &tiles, Pred pred) {
    TileMask m;
    for (int t = 0; t < tiles.size(); t++)
        if (pred(tiles.tile(t))) m.set(t);
    return m;
}

// Every edge cell may only hold tiles whose outward-facing sockets are not ROAD.
static void constrainNoRoadExits(const Tileset &tiles, Solver &solver) {
    auto noRoadOn = [&](Dir d) {
        return tilesWhere(tiles, [d](const Tile &t) { return t.sockets[d] != Socket::ROAD; });
    };
    for (int z = 0; z < solver.depth(); z++) {
        for (int x = 0; x < solver.width(); x++) {
            TileMask allowed = tiles.all();
            bool edge = false;
            if (z == 0)                  { allowed &= noRoadOn(NORTH); edge = true; }
            if (z == solver.depth() - 1) { allowed &= noRoadOn(SOUTH); edge = true; }
            if (x == 0)                  { allowed &= noRoadOn(WEST);  edge = true; }
            if (x == solver.width() - 1) { allowed &= noRoadOn(EAST);  edge = true; }
            if (edge) solver.constrainCell(x, z, allowed);
        }
    }
}

// Edge cells must carry a road running along the edge (and none pointing off the map),
// which forces one continuous road around the perimeter.
static void constrainRingRoad(const Tileset &tiles, Solver &solver) {
    auto where = [&](Dir d, bool road) {
        return tilesWhere(tiles, [d, road](const Tile &t) { return (t.sockets[d] == Socket::ROAD) == road; });
    };
    int W = solver.width(), D = solver.depth();
    for (int z = 0; z < D; z++) {
        for (int x = 0; x < W; x++) {
            bool n = z == 0, s = z == D - 1, w = x == 0, e = x == W - 1;
            if (!(n || s || w || e)) continue;
            TileMask allowed = tiles.all();
            if (n) allowed &= where(NORTH, false);
            if (s) allowed &= where(SOUTH, false);
            if (w) allowed &= where(WEST, false);
            if (e) allowed &= where(EAST, false);
            // Along the top/bottom edges the road runs east-west; along the sides, north-south.
            if ((n || s) && !w) allowed &= where(WEST, true);
            if ((n || s) && !e) allowed &= where(EAST, true);
            if ((w || e) && !n) allowed &= where(NORTH, true);
            if ((w || e) && !s) allowed &= where(SOUTH, true);
            solver.constrainCell(x, z, allowed);
        }
    }
}

Tileset makePresetTileset(const std::string &name) {
    const Socket R = Socket::ROAD, W = Socket::SIDEWALK;

    if (name == "loops") {
        Tileset ts;
        ts.addTile(TileKind::ROAD_STRAIGHT, "road_straight", '|', { R, W, R, W }, 1.0f);
        ts.addTile(TileKind::ROAD_CORNER,   "road_corner",   '+', { R, R, W, W }, 1.0f);
        ts.buildCompatibility();
        return ts;
    }
    if (name == "contradiction") {
        Tileset ts;
        ts.addTile(TileKind::ROAD_CROSS, "road_cross", 'X', { R, R, R, R }, 1.0f, false);
        ts.addTile(TileKind::ROAD_END,   "road_end",   'o', { R, W, W, W }, 1.0f);
        ts.buildCompatibility();
        return ts;
    }
    return Tileset::makeCityTileset();   // default, ringroad, plaza
}

void applyPresetConstraints(const std::string &name, const Tileset &tiles, Solver &solver) {
    if (name == "loops" || name == "contradiction") {
        constrainNoRoadExits(tiles, solver);
    }
    if (name == "ringroad") {
        constrainRingRoad(tiles, solver);
    }
    if (name == "plaza") {
        TileMask plaza = tilesWhere(tiles, [](const Tile &t) { return t.kind == TileKind::PLAZA; });
        solver.constrainCell(solver.width() / 2, solver.depth() / 2, plaza);
    }
}

} // namespace wfc
