#pragma once

#include <cmath>
#include <cstddef>

namespace gt::dsp {

// RMS level of `count` samples in dBFS (full-scale sine peak 1.0 reads about -3 dBFS).
inline float rmsDbfs(const float* x, size_t count) {
    double sum = 0.0;
    for (size_t i = 0; i < count; ++i) sum += static_cast<double>(x[i]) * x[i];
    const double rms = count > 0 ? std::sqrt(sum / static_cast<double>(count)) : 0.0;
    return rms > 1e-6 ? static_cast<float>(20.0 * std::log10(rms)) : -120.0f;
}

// Level gate with hysteresis (research R6): opens at -50 dBFS, closes below -56 dBFS.
class LevelGate {
public:
    static constexpr float kOpenDb = -50.0f;
    static constexpr float kCloseDb = -56.0f;

    // Returns true while the gate is open.
    bool update(float levelDb) {
        if (open_) {
            if (levelDb < kCloseDb) open_ = false;
        } else if (levelDb >= kOpenDb) {
            open_ = true;
        }
        return open_;
    }

    bool isOpen() const { return open_; }
    void reset() { open_ = false; }

private:
    bool open_ = false;
};

}  // namespace gt::dsp
