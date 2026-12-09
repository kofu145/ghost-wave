#pragma once
#include <cstdint>
#include <random>
#include <vector>

// Source of jitter offsets in [0, 1) for sampling area lights.
//   Jitter::random(seed) -> pseudo-random values, for rendering
//   Jitter::sequence({...}) -> fixed cyclic values, for deterministic tests
class Jitter {
public:
    static Jitter random(uint32_t seed) {
        Jitter j;
        j.m_mode = Mode::Random;
        j.m_rng.seed(seed);
        return j;
    }

    static Jitter sequence(std::vector<float> values) {
        Jitter j;
        j.m_mode = Mode::Sequence;
        j.m_seq = std::move(values);
        return j;
    }

    float next() {
        if (m_mode == Mode::Sequence) {
            float v = m_seq[m_i];
            m_i = (m_i + 1) % m_seq.size(); //wraps around: 0.1, 0.5, 1.0, 0.1, ...
            return v;
        }
        return m_dist(m_rng);
    }

private:
    enum class Mode { Random, Sequence };
    Mode m_mode = Mode::Random;
    std::mt19937 m_rng;
    std::uniform_real_distribution<float> m_dist{0.f, 1.f};
    std::vector<float> m_seq;
    size_t m_i = 0;
};
