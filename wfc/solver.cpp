#include "solver.h"
#include <cmath>
#include <limits>
#include <sstream>

namespace wfc {

Solver::Solver(const Tileset &tiles, int width, int depth, uint32_t seed)
    : m_tiles(tiles), m_w(width), m_d(depth), m_seed(seed), m_rng(seed) {}

void Solver::constrainCell(int x, int z, const TileMask &allowed) {
    m_constraints.push_back({ idx(x, z), allowed });
}

void Solver::constrainBorder(const TileMask &allowed) {
    for (int x = 0; x < m_w; x++) { constrainCell(x, 0, allowed); constrainCell(x, m_d - 1, allowed); }
    for (int z = 0; z < m_d; z++) { constrainCell(0, z, allowed); constrainCell(m_w - 1, z, allowed); }
}

void Solver::reset() {
    m_rng.seed(m_seed);
    m_wave.assign(m_w * m_d, m_tiles.all());
}

bool Solver::applyConstraints() {
    for (auto &[cell, allowed] : m_constraints) {
        m_wave[cell] &= allowed;
        if (m_wave[cell].none()) return false;
        if (!propagate(cell)) return false;
    }
    return true;
}

bool Solver::run(int maxRestarts) {
    for (m_restarts = 0; m_restarts <= maxRestarts; m_restarts++) {
        reset();
        bool ok = applyConstraints();
        while (ok) {
            int cell = lowestEntropyCell();
            if (cell < 0) return true; // everything collapsed
            collapse(cell);
            ok = propagate(cell);
        }
        m_seed++; //contradiction, try the next seed
    }
    return false;
}

double Solver::entropy(int cell) const {
    // Shannon entropy over the weights of the tiles still possible in this cell:
    //   H = log(sum w) - (sum w*log w) / (sum w)
    double sumW = 0, sumWLogW = 0;
    for (int t = 0; t < m_tiles.size(); t++) {
        if (m_wave[cell].test(t)) {
            double w = m_tiles.tile(t).weight;
            sumW += w;
            sumWLogW += w * std::log(w);
        }
    }
    return std::log(sumW) - sumWLogW / sumW;
}

int Solver::lowestEntropyCell() {
    //   return the uncollapsed cell (more than one tile possible) with the lowest entropy.
    //   Add a tiny random noise term (e.g. 1e-6 * uniform) to break ties.
    //   Return -1 if every cell has exactly one tile.
    std::uniform_real_distribution<double> noise(0.0, 1e-6);
    int best = -1;
    double bestH = std::numeric_limits<double>::infinity();

    for (int c = 0; c < m_w * m_d; c++) {
        if (m_wave[c].count() <= 1) continue;   // already decided
        double h = entropy(c) + noise(m_rng);
        if (h < bestH) { bestH = h; best = c; }
    }
    return best;
}

void Solver::collapse(int cell) {
    // pick one of the remaining tiles in m_wave[cell] at random, weighted by
    // Tile::weight (std::discrete_distribution works well), and set the mask to only that tile.
    std::vector<int> options;
    std::vector<double> weights;
    for (int t = 0; t < m_tiles.size(); t++) {
        if (m_wave[cell].test(t)) {
            options.push_back(t);
            weights.push_back(m_tiles.tile(t).weight);
        }
    }

    std::discrete_distribution<int> pick(weights.begin(), weights.end());
    int chosen = options[pick(m_rng)];

    m_wave[cell].reset();
    m_wave[cell].set(chosen);
}

bool Solver::propagate(int startCell) {
    // TODO: stack-based propagation.
    //   push startCell
    //   while stack not empty:
    //     pop cell; for each Dir d with an in-bounds neighbor n:
    //       allowed = OR of m_tiles.compatible(t, d) for every t still in m_wave[cell]
    //       newMask = m_wave[n] & allowed
    //       if newMask.none()      -> return false (contradiction)
    //       if newMask != m_wave[n] -> m_wave[n] = newMask; push n

    std::vector<int> stack{startCell};

    while (!stack.empty()) {
        int cell = stack.back();
        stack.pop_back();
        int x = cell % m_w, z = cell / m_w;

        for (int d = 0; d < 4; d++) {
            int nx = x + dx(Dir(d)), nz = z + dz(Dir(d));
            if (!inBounds(nx, nz)) continue;
            int n = idx(nx, nz);

            TileMask allowed;
            for (int t = 0; t < m_tiles.size(); t++)
                if (m_wave[cell].test(t))
                    allowed |= m_tiles.compatible(t, Dir(d));

            TileMask newMask = m_wave[n] & allowed;
            if (newMask.none()) return false; // nothing fits,  contradiction
            if (newMask != m_wave[n]) {  // neighbor shrank, ripple outward
                m_wave[n] = newMask;
                stack.push_back(n);
            }
        }
    }
    return true;
}

int Solver::tileAt(int x, int z) const {
    const TileMask &m = m_wave[idx(x, z)];
    if (m.count() != 1) return -1;
    for (int t = 0; t < m_tiles.size(); t++) if (m.test(t)) return t;
    return -1;
}

std::string Solver::toAscii() const {
    std::ostringstream out;
    for (int z = 0; z < m_d; z++) {
        for (int x = 0; x < m_w; x++) {
            int t = tileAt(x, z);
            out << (t < 0 ? '?' : m_tiles.tile(t).glyph);
        }
        out << '\n';
    }
    return out.str();
}

bool Solver::validate() const {
    for (int z = 0; z < m_d; z++)
        for (int x = 0; x < m_w; x++) {
            int a = tileAt(x, z);
            if (a < 0) return false;
            for (Dir d : { EAST, SOUTH }) { // each pair checked once
                int nx = x + dx(d), nz = z + dz(d);
                if (!inBounds(nx, nz)) continue;
                int b = tileAt(nx, nz);
                if (b < 0 || !m_tiles.compatible(a, d).test(b)) return false;
            }
        }
    return true;
}

}
