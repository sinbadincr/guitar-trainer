#pragma once

#include <cstddef>
#include <vector>

#include "gt/dsp/spectral_frame.h"

namespace gt::dsp {

struct MpmResult {
    bool valid = false;
    float frequencyHz = 0;
    float clarity = 0;        // NSDF peak height, 0..1
    float periodSamples = 0;
};

// McLeod Pitch Method (research R2): NSDF through FFT autocorrelation, key-maximum picking,
// parabolic interpolation. A pitch is reported only when the frame holds at least two periods
// of it, so a short post-onset span can still resolve high notes early.
class MpmPitch {
public:
    static constexpr float kKeyMaximumThreshold = 0.93f;

    explicit MpmPitch(float sampleRate);

    // `count` <= SpectralFrame::kWindowSize samples.
    MpmResult detect(const float* samples, size_t count);

    SpectralFrame& frame() { return frame_; }

private:
    float sampleRate_;
    size_t minLag_;
    SpectralFrame frame_;
    std::vector<float> autocorr_;
    std::vector<float> nsdf_;
};

}  // namespace gt::dsp
