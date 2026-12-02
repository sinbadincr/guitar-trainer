#pragma once

#include <cmath>
#include <cstddef>
#include <random>
#include <vector>

namespace gt::testing {

constexpr double kPi = 3.14159265358979323846;

inline double midiToHz(int midi, double centsOffset = 0.0) {
    return 440.0 * std::pow(2.0, (midi - 69) / 12.0 + centsOffset / 1200.0);
}

struct ToneSpec {
    double frequencyHz = 440.0;
    double amplitude = 0.3;            // peak amplitude of the fundamental
    std::vector<double> harmonics;     // relative amplitudes of partials 2, 3, ...; empty = sine
    double decaySeconds = 0.0;         // exponential decay time constant; 0 = sustained
    double durationSeconds = 1.0;
    double sampleRate = 48000.0;
};

// A guitar-like decaying tone: harmonics fall off as 1/n.
inline std::vector<double> guitarHarmonics(size_t count = 5) {
    std::vector<double> h;
    for (size_t n = 2; n < 2 + count; ++n) h.push_back(0.8 / static_cast<double>(n - 1));
    return h;
}

inline std::vector<float> generateTone(const ToneSpec& spec) {
    const size_t n = static_cast<size_t>(spec.durationSeconds * spec.sampleRate);
    std::vector<float> out(n);
    for (size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / spec.sampleRate;
        double v = std::sin(2.0 * kPi * spec.frequencyHz * t);
        for (size_t k = 0; k < spec.harmonics.size(); ++k) {
            const double partial = static_cast<double>(k + 2);
            // Fixed phase offsets keep partials from lining up into one sharp peak.
            v += spec.harmonics[k] * std::sin(2.0 * kPi * spec.frequencyHz * partial * t + 0.7 * partial);
        }
        double env = spec.amplitude;
        if (spec.decaySeconds > 0.0) env *= std::exp(-t / spec.decaySeconds);
        out[i] = static_cast<float>(env * v);
    }
    return out;
}

// Adds white Gaussian noise so that signal RMS / noise RMS equals `snrDb`.
inline void addNoiseAtSnr(std::vector<float>& signal, double snrDb, unsigned seed = 1) {
    double power = 0.0;
    for (float s : signal) power += static_cast<double>(s) * s;
    power /= static_cast<double>(signal.size());
    const double noiseRms = std::sqrt(power / std::pow(10.0, snrDb / 10.0));
    std::mt19937 rng(seed);
    std::normal_distribution<double> dist(0.0, noiseRms);
    for (float& s : signal) s += static_cast<float>(dist(rng));
}

// White Gaussian noise at a given RMS level in dBFS.
inline std::vector<float> whiteNoise(size_t count, double rmsDbfs, unsigned seed = 1) {
    std::mt19937 rng(seed);
    std::normal_distribution<double> dist(0.0, std::pow(10.0, rmsDbfs / 20.0));
    std::vector<float> out(count);
    for (float& s : out) s = static_cast<float>(dist(rng));
    return out;
}

inline std::vector<float> silence(size_t count) { return std::vector<float>(count, 0.0f); }

}  // namespace gt::testing
