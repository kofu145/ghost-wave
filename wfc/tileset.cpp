#include "tileset.h"
#include <cassert>

namespace wfc {

static std::array<Socket, 4> rotateCW(const std::array<Socket, 4> &s) {
    // After a clockwise quarter turn, what used to face West now faces North.
    return { s[WEST], s[NORTH], s[EAST], s[SOUTH] };
}

void Tileset::addTile(TileKind kind, const std::string &name, char glyph,
                      std::array<Socket, 4> sockets, float weight, bool rotate) {
    // maze case, adjusting
    // int count = rotate ? 4 : 1;
    // std::array<Socket, 4> s = sockets;
    // for (int r = 0; r < count; r++) {
    //     bool duplicate = false;
    //     for (const Tile &t : m_tiles)
    //         if (t.kind == kind && t.sockets == s) { duplicate = true; break; }
    //     if (!duplicate) {
    //         assert(int(m_tiles.size()) < MAX_TILES);
    //         m_tiles.push_back({ kind, name + "_r" + std::to_string(r), glyph, s, r, weight });
    //     }
    //     s = rotateCW(s);
    // }

    // pass 1
    // collect the distinct rotations of this tile
    std::vector<std::pair<int, std::array<Socket, 4>>> variants;   // (rotation, sockets)
    std::array<Socket, 4> s = sockets;
    int count = rotate ? 4 : 1;
    for (int r = 0; r < count; r++) {
        bool duplicate = false;
        for (auto &[vr, vs] : variants)
            if (vs == s) { duplicate = true; break; }
        if (!duplicate) variants.push_back({ r, s });
        s = rotateCW(s);
    }

    // pass 2
    // add them, splitting the weight to get the total for this tile type
    float each = weight / float(variants.size());
    for (auto &[r, vs] : variants) {
        assert(int(m_tiles.size()) < MAX_TILES);
        m_tiles.push_back({ kind, name + "_r" + std::to_string(r), glyph, vs, r, each });
    }

}


void Tileset::buildCompatibility() {
    m_compat.assign(m_tiles.size(), {});
    for (int a = 0; a < size(); a++)
        for (int d = 0; d < 4; d++)
            for (int b = 0; b < size(); b++)
                if (m_tiles[a].sockets[d] == m_tiles[b].sockets[opposite(Dir(d))])
                    m_compat[a][d].set(b);
}

TileMask Tileset::all() const {
    TileMask m;
    for (int t = 0; t < size(); t++) m.set(t);
    return m;
}

Tileset Tileset::makeCityTileset() {
    using S = Socket;
    const S R = S::ROAD, W = S::SIDEWALK;
    Tileset ts;
    //            kind                     name          glyph  sockets N  E  S  W    weight
    ts.addTile(TileKind::ROAD_STRAIGHT, "road_straight", '|', { R, W, R, W }, 3.0f);
    ts.addTile(TileKind::ROAD_CORNER,   "road_corner",   '+', { R, R, W, W }, 0.5f);
    ts.addTile(TileKind::ROAD_T,        "road_t",        'T', { R, R, R, W }, 1.0f);
    ts.addTile(TileKind::ROAD_CROSS,    "road_cross",    'X', { R, R, R, R }, 1.5f, false);
    ts.addTile(TileKind::ROAD_END,      "road_end",      'o', { R, W, W, W }, 0.05f);
    ts.addTile(TileKind::BUILDING,      "building",      'b', { W, W, W, W }, 4.0f, false);
    ts.addTile(TileKind::TOWER,         "tower",         'B', { W, W, W, W }, 1.0f, false);
    ts.addTile(TileKind::PARK,          "park",          '*', { W, W, W, W }, 0.6f, false);
    ts.addTile(TileKind::PLAZA,         "plaza",         '#', { W, W, W, W }, 0.3f, false);
    ts.buildCompatibility();
    return ts;
}

}