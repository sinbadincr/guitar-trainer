#pragma once

#include <algorithm>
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


// ---------------------------------------------------------------------------------------------
// Plucked string as a phone microphone delivers it (research.md R12 addendum).
//
// A real low string is not a clean sine: its partials are slightly stretched (stiffness), the
// pluck position decides which partials are strong, upper partials die faster, the pitch glides
// sharp for a moment after the attack, and a phone microphone removes most of the energy below
// about 100 Hz. The tuner has to name the string from this, not from a textbook tone.
// ---------------------------------------------------------------------------------------------
struct PluckSpec {
    double f0 = 82.4069;
    double amplitude = 0.3;          // peak of the final signal
    double durationSeconds = 1.5;
    double sampleRate = 48000.0;
    int partials = 16;
    double stiffness = 1e-4;         // f_k = k * f0 * sqrt(1 + B * k^2)
    double pluckPosition = 0.13;     // amplitude of partial k ~ |sin(pi * k * p)| / k^2
    double decaySeconds = 3.0;       // partial k decays with 3 s / (1 + 0.02 k^2)
    double glideCents = 20.0;        // attack pitch glide, decaying with glideTauSeconds
    double glideTauSeconds = 0.08;
    double noiseBurstSeconds = 0.003;
    double noiseBurstLevel = 0.3;    // relative to the partial sum's peak
    bool phoneMic = true;            // 4th-order Butterworth high-pass
    double highPassHz = 180.0;       // about -27 dB at 82 Hz
    double resonanceHz = 0.0;        // a phone body or microphone cavity resonance (0 = none)
    double resonanceGainDb = 12.0;
    double resonanceQ = 3.0;
    // Calibrated model (research.md R14, first real-device evidence). When `partialDb` is not empty
    // it replaces the physical amplitude law: partial k has level partialDb[k-1] dB (partials
    // beyond the table fall 6 dB per octave from the last entry). `decayDbPerSecond` replaces the
    // per-partial decay time, `levelDbfs` sets the RMS 0.15-0.35 s after the attack, and
    // `noiseDbfs` adds the measured room and microphone noise floor (white plus a low-frequency
    // part). `beatDepth` modulates each partial's amplitude slowly, as the two polarisations of a
    // real string do, which is what keeps real NSDF peaks below 1.
    std::vector<double> partialDb;
    double decayDbPerSecond = 0.0;
    double levelDbfs = 0.0;      // 0 = keep `amplitude`
    double noiseDbfs = -200.0;   // -200 = no noise
    double beatDepth = 0.0;
    double flutterCents = 0.0;   // slow pitch wobble of the whole string (2-5 Hz), as a real low string has
    bool removeFundamental = false;
    double dampFromSeconds = -1.0;   // when >= 0, the partials in dampMask die fast from here on
    unsigned dampMask = 0;           // bit k-1 selects partial k (partials 1, 2, 4, 5 = 0b11011)
    double dampTauSeconds = 0.02;
    unsigned seed = 1;
};

// One second-order high-pass section (RBJ cookbook), direct form I.
class HighPassSection {
public:
    HighPassSection(double cutoffHz, double q, double sampleRate) {
        const double w0 = 2.0 * kPi * cutoffHz / sampleRate;
        const double c = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0_ = (1.0 + c) / 2.0 / a0;
        b1_ = -(1.0 + c) / a0;
        b2_ = b0_;
        a1_ = -2.0 * c / a0;
        a2_ = (1.0 - alpha) / a0;
    }
    double process(double x) {
        const double y = b0_ * x + b1_ * x1_ + b2_ * x2_ - a1_ * y1_ - a2_ * y2_;
        x2_ = x1_;
        x1_ = x;
        y2_ = y1_;
        y1_ = y;
        return y;
    }

private:
    double b0_, b1_, b2_, a1_, a2_;
    double x1_ = 0, x2_ = 0, y1_ = 0, y2_ = 0;
};

// Peaking filter (RBJ cookbook): boosts a narrow band, as a cavity resonance does.
class PeakingSection {
public:
    PeakingSection(double centreHz, double gainDb, double q, double sampleRate) {
        const double a = std::pow(10.0, gainDb / 40.0);
        const double w0 = 2.0 * kPi * centreHz / sampleRate;
        const double c = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        const double a0 = 1.0 + alpha / a;
        b0_ = (1.0 + alpha * a) / a0;
        b1_ = -2.0 * c / a0;
        b2_ = (1.0 - alpha * a) / a0;
        a1_ = -2.0 * c / a0;
        a2_ = (1.0 - alpha / a) / a0;
    }
    double process(double x) {
        const double y = b0_ * x + b1_ * x1_ + b2_ * x2_ - a1_ * y1_ - a2_ * y2_;
        x2_ = x1_;
        x1_ = x;
        y2_ = y1_;
        y1_ = y;
        return y;
    }

private:
    double b0_, b1_, b2_, a1_, a2_;
    double x1_ = 0, x2_ = 0, y1_ = 0, y2_ = 0;
};

// Levels of partials 1..10 in dB relative to the strongest partial, and the decay in dB per second,
// measured on the Redmi 9T's built-in microphone (median of 4 to 6 labelled plucks per string,
// session 2 of 2026-12-02). They include the microphone's response. E4 was not recorded and uses the
// G3 numbers as an assumption.
inline std::vector<double> measuredProfileDb(int stringNumber) {
    switch (stringNumber) {
        case 6: return {-17.8, -0.5, -10.5, -0.2, -6.1, -13.3, -11.6, -22.8, -15.0, -31.1};
        case 5: return {-7.3, 0.0, -23.1, -15.0, -21.0, -32.4, -30.3, -33.2, -46.3, -40.7};
        case 4: return {0.0, -0.5, -13.2, -8.2, -19.7, -31.5, -35.2, -24.0, -34.1, -35.9};
        case 3:
        case 1: return {0.0, -8.1, -19.6, -24.7, -27.9, -25.0, -44.5, -36.3, -36.6, -44.8};
        case 2: return {0.0, -5.6, -16.3, -27.1, -12.9, -26.3, -36.9, -24.5, -31.8, -36.6};
    }
    return {};
}

inline double measuredDecayDbPerSecond(int stringNumber) {
    switch (stringNumber) {
        case 6: return 5.9;
        case 5: return 9.7;
        case 4: return 10.0;
        case 3:
        case 1: return 5.9;
        case 2: return 19.9;
    }
    return 8.0;
}

// RMS level 0.15 to 0.35 s after the attack, in dBFS: median of the labelled plucks. E4 was not
// recorded and uses the G3 number. The weaker low E sits closer to the noise floor (-62 dBFS), which
// is what pulls its NSDF peak to 0.92 on the device.
inline double measuredLevelDbfs(int stringNumber) {
    switch (stringNumber) {
        case 6: return -51.1;
        case 5: return -44.5;
        case 4: return -47.0;
        case 3:
        case 1: return -45.7;
        case 2: return -46.7;
    }
    return -47.0;
}

// A pluck that matches what the device measured: the profile above, the measured decay, a level of
// per-string RMS level right after the attack, the measured noise floor (-62 dBFS RMS), and slow amplitude
// beating of the partials. `f0` is the true fundamental, so the exact answer is known.
inline PluckSpec measuredPluckSpec(int stringNumber, double f0, double seconds = 1.5, unsigned seed = 1) {
    PluckSpec spec;
    spec.f0 = f0;
    spec.durationSeconds = seconds;
    spec.partialDb = measuredProfileDb(stringNumber);
    spec.decayDbPerSecond = measuredDecayDbPerSecond(stringNumber);
    spec.levelDbfs = measuredLevelDbfs(stringNumber);
    spec.noiseDbfs = -62.0;
    spec.beatDepth = 0.15;
    spec.stiffness = stringNumber >= 5 ? 1e-4 : 3e-5;
    spec.phoneMic = false;  // the measured profile already contains the microphone
    spec.noiseBurstLevel = 0.0;
    spec.seed = seed;
    return spec;
}

inline std::vector<float> pluckedString(const PluckSpec& spec) {
    const size_t n = static_cast<size_t>(spec.durationSeconds * spec.sampleRate);
    std::vector<double> x(n, 0.0);
    const double nyquist = spec.sampleRate / 2.0;

    for (int k = 1; k <= spec.partials; ++k) {
        if (k == 1 && spec.removeFundamental) continue;
        const double fk = k * spec.f0 * std::sqrt(1.0 + spec.stiffness * k * k);
        if (fk >= nyquist * 0.95) break;
        double amp = std::fabs(std::sin(kPi * k * spec.pluckPosition)) / (static_cast<double>(k) * k);
        if (!spec.partialDb.empty()) {
            const size_t last = spec.partialDb.size();
            const double db = static_cast<size_t>(k) <= last
                                  ? spec.partialDb[static_cast<size_t>(k) - 1]
                                  : spec.partialDb[last - 1] - 6.0 * std::log2(static_cast<double>(k) / last);
            amp = std::pow(10.0, db / 20.0);
        }
        double tau = spec.decaySeconds / (1.0 + 0.02 * k * k);
        if (spec.decayDbPerSecond > 0.0) {
            // 20 / (D ln 10) is the time constant of a D dB/s decay; upper partials die a little faster.
            tau = 20.0 / (spec.decayDbPerSecond * std::log(10.0)) / (1.0 + 0.05 * (k - 1));
        }
        std::mt19937 partialRng(spec.seed * 7919u + static_cast<unsigned>(k));
        std::uniform_real_distribution<double> unit(0.0, 1.0);
        const double beatHz = 0.8 + 2.2 * unit(partialRng);
        const double beatPhase = 2.0 * kPi * unit(partialRng);
        std::mt19937 flutterRng(spec.seed * 104729u);  // the same wobble for every partial
        std::uniform_real_distribution<double> funit(0.0, 1.0);
        const double flutterHz = 2.0 + 3.0 * funit(flutterRng);
        const double flutterPhase = 2.0 * kPi * funit(flutterRng);
        const bool damped = spec.dampFromSeconds >= 0.0 && ((spec.dampMask >> (k - 1)) & 1u) != 0u;

        double phase = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double t = static_cast<double>(i) / spec.sampleRate;
            double cents = spec.glideCents * std::exp(-t / spec.glideTauSeconds);
            if (spec.flutterCents > 0.0) cents += spec.flutterCents * std::sin(2.0 * kPi * flutterHz * t + flutterPhase);
            const double glide = std::pow(2.0, cents / 1200.0);
            phase += 2.0 * kPi * fk * glide / spec.sampleRate;
            double env = amp * std::exp(-t / tau);
            if (spec.beatDepth > 0.0) env *= 1.0 + spec.beatDepth * std::sin(2.0 * kPi * beatHz * t + beatPhase);
            if (damped && t > spec.dampFromSeconds) env *= std::exp(-(t - spec.dampFromSeconds) / spec.dampTauSeconds);
            x[i] += env * std::sin(phase);
        }
    }

    double peak = 0.0;
    for (double v : x) peak = std::max(peak, std::fabs(v));

    // A short burst of noise as the pick leaves the string.
    std::mt19937 rng(spec.seed);
    std::normal_distribution<double> noise(0.0, 1.0);
    const size_t burst = static_cast<size_t>(spec.noiseBurstSeconds * spec.sampleRate);
    for (size_t i = 0; i < burst && i < n; ++i) {
        x[i] += spec.noiseBurstLevel * peak * noise(rng) * (1.0 - static_cast<double>(i) / static_cast<double>(burst));
    }

    if (spec.phoneMic) {
        // Two sections with the Q of a 4th-order Butterworth.
        HighPassSection a(spec.highPassHz, 0.5412, spec.sampleRate);
        HighPassSection b(spec.highPassHz, 1.3066, spec.sampleRate);
        for (double& v : x) v = b.process(a.process(v));
    }
    if (spec.resonanceHz > 0.0) {
        PeakingSection r(spec.resonanceHz, spec.resonanceGainDb, spec.resonanceQ, spec.sampleRate);
        for (double& v : x) v = r.process(v);
    }

    peak = 0.0;
    for (double v : x) peak = std::max(peak, std::fabs(v));
    double gain = peak > 0.0 ? spec.amplitude / peak : 0.0;
    if (spec.levelDbfs != 0.0) {
        // RMS of the window 0.15 to 0.35 s after the attack.
        const size_t a = std::min(n, static_cast<size_t>(0.15 * spec.sampleRate));
        const size_t b = std::min(n, static_cast<size_t>(0.35 * spec.sampleRate));
        double sum = 0.0;
        for (size_t i = a; i < b; ++i) sum += x[i] * x[i];
        const double rms = b > a ? std::sqrt(sum / static_cast<double>(b - a)) : 0.0;
        gain = rms > 0.0 ? std::pow(10.0, spec.levelDbfs / 20.0) / rms : 0.0;
    }
    std::vector<float> out(n);
    for (size_t i = 0; i < n; ++i) out[i] = static_cast<float>(x[i] * gain);

    if (spec.noiseDbfs > -150.0) {
        // White noise plus a one-pole low-pass copy (150 Hz): the quietest stretch of the real
        // recordings has more energy below 200 Hz and above 6 kHz than in between.
        std::mt19937 noiseRng(spec.seed + 12345u);
        std::normal_distribution<double> g(0.0, 1.0);
        const double a = std::exp(-2.0 * kPi * 150.0 / spec.sampleRate);
        double lp = 0.0;
        std::vector<double> noise(n);
        double power = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double w = g(noiseRng);
            lp = a * lp + (1.0 - a) * w;
            noise[i] = w + 6.0 * lp;
            power += noise[i] * noise[i];
        }
        const double scale = std::pow(10.0, spec.noiseDbfs / 20.0) / std::sqrt(power / static_cast<double>(n));
        for (size_t i = 0; i < n; ++i) out[i] += static_cast<float>(noise[i] * scale);
    }
    return out;
}

}  // namespace gt::testing
