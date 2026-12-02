#pragma once

#include <cstddef>

#include "gt/dsp/mpm_pitch.h"
#include "gt/dsp/open_strings.h"

namespace gt::dsp {

struct StringResult {
    bool valid = false;     // a string was recognised
    bool waiting = false;   // a string looks likely but the frame is too short to rule out a
                            // lower string whose harmonic it could be (research R14 step 3)
    int string = 0;         // 6 .. 1
    double frequencyHz = 0.0;
    float cents = 0.0f;     // from the string's target, -200 .. +200
    float clarity = 0.0f;   // NSDF peak height of the chosen string
};

// Decides which open string is sounding (research R14). Each string is searched only in its own
// lag window; a string that could be the harmonic of a lower one is checked against that lower
// string with the NSDF and the harmonic energy of the shared FFT before it is reported.
//
// Not thread safe. All buffers are allocated in the constructor.
class StringDetector {
public:
    static constexpr float kMinClarity = 0.85f;           // a string needs a peak at least this high
    static constexpr float kLowerStringClarity = 0.85f;   // and the lower string at least this high
    // Share of the harmonic energy that only the lower string explains. Measured on the synthetic
    // microphone model: a real B3, E4, D3 or G3 gives at most 0.0014, a low E under a strong 249 Hz
    // resonance gives 0.042 to 0.068. Real recordings must confirm the margin (T054, T060).
    static constexpr float kMinForeignEnergy = 0.03f;
    static constexpr float kMinLockedForeignEnergy = 0.01f;

    explicit StringDetector(float sampleRate);

    // `count` samples (<= SpectralFrame::kWindowSize). lockedString is 0 for automatic mode or the
    // string number 6 .. 1 to look at only that string (research R14 locked mode).
    StringResult detect(const float* samples, size_t count, int lockedString = 0);

    // The frame the last call used (spectrum for other consumers).
    SpectralFrame& frame() { return nsdf_.frame(); }

private:
    struct Peak {
        bool found = false;
        double lag = 0.0;
        float value = 0.0f;
    };

    Peak findPeak(size_t stringIndex, size_t maxLag) const;
    float foreignEnergy(double fundamentalHz, int m);
    bool hasShorterPeriodOutsideWindows(double lag, size_t maxLag) const;
    StringResult decideAuto(size_t maxLag, bool* waiting);

    float sampleRate_;
    MpmPitch nsdf_;
    bool windowedReady_ = false;
    Peak peaks_[kOpenStringCount];
};

}  // namespace gt::dsp
