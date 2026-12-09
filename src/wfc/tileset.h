#pragma once
#include <array>
#include <bitset>
#include <string>
#include <vector>

namespace wfc {

constexpr int MAX_TILES = 64;
using TileMask = std::bitset<MAX_TILES>;

// Grid lies in the xz-plane. North = -z, East = +x.
enum Dir { NORTH = 0, EAST = 1, SOUTH = 2, WEST = 3 };
inline Dir opposite(Dir d) { return Dir((d + 2) % 4); }
inline int dx(Dir d) { return d == EAST ? 1 : (d == WEST ? -1 : 0); }
inline int dz(Dir d) { return d == SOUTH ? 1 : (d == NORTH ? -1 : 0); }

enum class Socket { ROAD, SIDEWALK, GRASS };

enum class TileKind {
    ROAD_STRAIGHT, ROAD_CORNER, ROAD_T, ROAD_CROSS, ROAD_END,
    BUILDING, TOWER, PARK, PLAZA, EMPTY
};

struct Tile {
    TileKind kind;
    std::string name;               // e.g. "road_corner_r1" (useful for debugging)
    char glyph;                     // for ASCII debug output
    std::array<Socket, 4> sockets;  // indexed by Dir: N, E, S, W
    int rotation = 0;               // quarter turns clockwise
    float weight = 1.f;
};

class Tileset {
public:
    // Adds a base tile. If rotate is true, also adds its 90/180/270 rotations,
    // skipping any rotation whose sockets duplicate one already added.
    void addTile(TileKind kind, const std::string &name, char glyph,
                 std::array<Socket, 4> sockets, float weight, bool rotate = true);

    // Call once after all addTile calls.
    void buildCompatibility();

    int size() const { return int(m_tiles.size()); }
    const Tile &tile(int t) const { return m_tiles[t]; }

    // Mask of tiles allowed on side d of tile t.
    const TileMask &compatible(int t, Dir d) const { return m_compat[t][d]; }

    // Mask of every tile (useful for initializing the wave).
    TileMask all() const;

    static Tileset makeCityTileset();

private:
    std::vector<Tile> m_tiles;
    std::vector<std::array<TileMask, 4>> m_compat;
};

} // namespace wfc
