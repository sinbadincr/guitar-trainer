#include "gt/dsp/mpm_pitch.h"

#include <algorithm>
#include <cmath>

namespace gt::dsp {

namespace {

struct Peak {
    float lag;
    float value;
};

// Vertex of the parabola through three NSDF samples around index i.
Peak interpolate(const std::vector<float>& y, size_t i) {
    const float a = y[i - 1];
    const float b = y[i];
    const float c = y[i + 1];
    const float denom = a - 2.0f * b + c;
    if (denom >= -1e-12f) return {static_cast<float>(i), b};
    const float d = 0.5f * (a - c) / denom;
    return {static_cast<float>(i) + d, b - 0.25f * (a - c) * d};
}

}  // namespace

MpmPitch::MpmPitch(float sampleRate)
    : sampleRate_(sampleRate),
      // Highest pitch we care about is ~2 kHz; shorter lags are the first NSDF lobe.
      minLag_(static_cast<size_t>(sampleRate / 2000.0f)),
      autocorr_(SpectralFrame::kFftSize),
      nsdf_(SpectralFrame::kFftSize) {}

bool MpmPitch::computeNsdf(const float* samples, size_t count, size_t maxLag) {
    const size_t n = std::min(count, SpectralFrame::kWindowSize);
    maxLag = std::min(maxLag, n / 2);

    frame_.load(samples, n);
    frame_.autocorrelation(autocorr_.data(), maxLag);

    // m(tau) = sum over j < n - tau of x[j]^2 + x[j + tau]^2, updated recursively.
    double m = 0.0;
    for (size_t j = 0; j < n; ++j) m += 2.0 * static_cast<double>(samples[j]) * samples[j];
    if (m < 1e-9) return false;

    nsdf_[0] = 1.0f;
    for (size_t tau = 1; tau <= maxLag; ++tau) {
        const double a = samples[tau - 1];
        const double b = samples[n - tau];
        m -= a * a + b * b;
        nsdf_[tau] = m > 1e-12 ? static_cast<float>(2.0 * autocorr_[tau] / m) : 0.0f;
    }
    return true;
}

MpmResult MpmPitch::detect(const float* samples, size_t count) {
    MpmResult result;
    const size_t n = std::min(count, SpectralFrame::kWindowSize);
    const size_t maxLag = n / 2;  // two periods must fit in the frame
    if (maxLag <= minLag_ + 2) return result;
    if (!computeNsdf(samples, n, maxLag)) return result;

    // Skip the first lobe around lag 0, then take the highest point of every positive lobe.
    size_t tau = 1;
    while (tau < maxLag && nsdf_[tau] > 0.0f) ++tau;
    while (tau < maxLag && nsdf_[tau] <= 0.0f) ++tau;

    Peak peaks[64];
    size_t peakCount = 0;
    while (tau < maxLag && peakCount < 64) {
        size_t best = tau;
        while (tau < maxLag && nsdf_[tau] > 0.0f) {
            if (nsdf_[tau] > nsdf_[best]) best = tau;
            ++tau;
        }
        const bool localMax = best > 0 && best < maxLag && nsdf_[best] >= nsdf_[best - 1] &&
                              nsdf_[best] > nsdf_[best + 1];
        if (localMax && best >= minLag_) peaks[peakCount++] = interpolate(nsdf_, best);
        while (tau < maxLag && nsdf_[tau] <= 0.0f) ++tau;
    }
    if (peakCount == 0) return result;

    float highest = 0.0f;
    for (size_t i = 0; i < peakCount; ++i) highest = std::max(highest, peaks[i].value);
    const float threshold = kKeyMaximumThreshold * highest;
    for (size_t i = 0; i < peakCount; ++i) {
        if (peaks[i].value >= threshold) {
            result.valid = true;
            result.periodSamples = peaks[i].lag;
            result.frequencyHz = sampleRate_ / peaks[i].lag;
            result.clarity = std::min(peaks[i].value, 1.0f);
            return result;
        }
    }
    return result;
}

}  // namespace gt::dsp
