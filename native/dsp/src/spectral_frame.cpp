#include "gt/dsp/spectral_frame.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "pffft.h"

namespace gt::dsp {

namespace {
float* allocFloats(size_t count) {
    auto* p = static_cast<float*>(pffft_aligned_malloc(count * sizeof(float)));
    if (p == nullptr) std::abort();  // construction-time failure, nothing sensible to recover
    std::memset(p, 0, count * sizeof(float));
    return p;
}
}  // namespace

SpectralFrame::SpectralFrame()
    : setup_(pffft_new_setup(static_cast<int>(kFftSize), PFFFT_REAL)),
      samples_(allocFloats(kFftSize)),
      spectrum_(allocFloats(kFftSize)),
      power_(allocFloats(kFftSize)),
      inverse_(allocFloats(kFftSize)),
      windowed_(allocFloats(kFftSize)),
      windowedSpectrum_(allocFloats(kFftSize)),
      work_(allocFloats(kFftSize)) {
    if (setup_ == nullptr) std::abort();
}

SpectralFrame::~SpectralFrame() {
    pffft_aligned_free(work_);
    pffft_aligned_free(windowedSpectrum_);
    pffft_aligned_free(windowed_);
    pffft_aligned_free(inverse_);
    pffft_aligned_free(power_);
    pffft_aligned_free(spectrum_);
    pffft_aligned_free(samples_);
    pffft_destroy_setup(setup_);
}

void SpectralFrame::load(const float* samples, size_t count) {
    length_ = std::min(count, kWindowSize);
    std::memcpy(samples_, samples, length_ * sizeof(float));
    std::memset(samples_ + length_, 0, (kFftSize - length_) * sizeof(float));
    pffft_transform_ordered(setup_, samples_, spectrum_, work_, PFFFT_FORWARD);
}

void SpectralFrame::computeWindowedSpectrum() {
    // Hann window w[i] = 0.5 - 0.5 cos(2 pi i / (n - 1)), built with the cosine recurrence so the
    // frame needs no trigonometry per sample.
    const size_t n = length_;
    std::memset(windowed_, 0, kFftSize * sizeof(float));
    if (n >= 2) {
        const double step = 2.0 * M_PI / static_cast<double>(n - 1);
        const double k = 2.0 * std::cos(step);
        double previous = std::cos(-step);  // cos(-step)
        double current = 1.0;               // cos(0)
        for (size_t i = 0; i < n; ++i) {
            windowed_[i] = samples_[i] * static_cast<float>(0.5 - 0.5 * current);
            const double next = k * current - previous;
            previous = current;
            current = next;
        }
    }
    pffft_transform_ordered(setup_, windowed_, windowedSpectrum_, work_, PFFFT_FORWARD);
}

void SpectralFrame::autocorrelation(float* out, size_t maxLag) {
    // Power spectrum in the same ordered layout, then an inverse FFT.
    power_[0] = spectrum_[0] * spectrum_[0];
    power_[1] = spectrum_[1] * spectrum_[1];
    for (size_t k = 1; k < kFftSize / 2; ++k) {
        const float re = spectrum_[2 * k];
        const float im = spectrum_[2 * k + 1];
        power_[2 * k] = re * re + im * im;
        power_[2 * k + 1] = 0.0f;
    }
    pffft_transform_ordered(setup_, power_, inverse_, work_, PFFFT_BACKWARD);

    // PFFFT's inverse is unnormalised.
    const float scale = 1.0f / static_cast<float>(kFftSize);
    const size_t n = std::min(maxLag, kFftSize - 1);
    for (size_t i = 0; i <= n; ++i) out[i] = inverse_[i] * scale;
}

}  // namespace gt::dsp
