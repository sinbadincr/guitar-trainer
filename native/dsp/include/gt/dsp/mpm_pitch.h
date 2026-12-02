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

    // Loads the samples into the shared frame and computes the NSDF for lags 0..maxLag
    // (maxLag <= count/2). Returns false when the frame is silent. The string detector (R14) reads
    // the NSDF and the frame's spectrum from here.
    bool computeNsdf(const float* samples, size_t count, size_t maxLag);
    const std::vector<float>& nsdf() const { return nsdf_; }

    SpectralFrame& frame() { return frame_; }

private:
    float sampleRate_;
    size_t minLag_;
    SpectralFrame frame_;
    std::vector<float> autocorr_;
    std::vector<float> nsdf_;
};

}  // namespace gt::dsp
