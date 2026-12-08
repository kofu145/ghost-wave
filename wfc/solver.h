#pragma once
#include "tileset.h"
#include <cstdint>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace wfc {

class Solver {
public:
    Solver(const Tileset &tiles, int width, int depth, uint32_t seed);

    // Constraints persist across restarts. Call before run().
    void constrainCell(int x, int z, const TileMask &allowed);
    void constrainBorder(const TileMask &allowed);  // every edge cell

    // Returns true on success. Restarts with seed+1, seed+2, ... on contradiction.
    bool run(int maxRestarts = 100);

    int width() const { return m_w; }
    int depth() const { return m_d; }
    int tileAt(int x, int z) const;   // -1 if not collapsed
    int restarts() const { return m_restarts; }
    uint32_t finalSeed() const { return m_seed; }

    std::string toAscii() const;
    bool validate() const;            // every adjacent pair is compatible

private:
    int idx(int x, int z) const { return z * m_w + x; }
    bool inBounds(int x, int z) const { return x >= 0 && z >= 0 && x < m_w && z < m_d; }

    void reset();                     // fresh wave + re-apply constraints
    bool applyConstraints();          // false if constraints alone contradict
    int lowestEntropyCell();          // -1 when all cells collapsed
    double entropy(int cell) const;
    void collapse(int cell);
    bool propagate(int startCell);    // false on contradiction

    const Tileset &m_tiles;
    int m_w, m_d;
    uint32_t m_seed;
    int m_restarts = 0;
    std::mt19937 m_rng;

    std::vector<TileMask> m_wave;
    std::vector<std::pair<int, TileMask>> m_constraints;
};

} // namespace wfc
