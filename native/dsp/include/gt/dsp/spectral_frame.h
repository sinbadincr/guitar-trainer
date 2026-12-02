#pragma once

#include <cstddef>

struct PFFFT_Setup;

namespace gt::dsp {

// Windowed analysis frame plus its FFT. This is the one DSP layer that pitch detection uses
// now and chroma/ML features will reuse later (constitution Principle V): the spectrum of the
// loaded frame is kept so a second consumer does not recompute it.
//
// All buffers are allocated in the constructor. Not thread safe; one owner thread.
class SpectralFrame {
public:
    static constexpr size_t kWindowSize = 1320;  // 27.5 ms at 48 kHz: two periods of E2 at -200 cents (R14)
    static constexpr size_t kFftSize = 2048;     // zero padded

    SpectralFrame();
    ~SpectralFrame();
    SpectralFrame(const SpectralFrame&) = delete;
    SpectralFrame& operator=(const SpectralFrame&) = delete;

    // Copies `count` (<= kWindowSize) samples into the frame, zero pads to kFftSize and
    // computes the forward FFT.
    void load(const float* samples, size_t count);

    size_t length() const { return length_; }
    const float* samples() const { return samples_; }

    // PFFFT ordered layout: [0] = DC (real), [1] = Nyquist (real), then (re, im) pairs for
    // bins 1 .. kFftSize/2 - 1.
    const float* spectrum() const { return spectrum_; }

    // Spectrum of the loaded samples under a Hann window, same layout as `spectrum()`. The plain
    // spectrum leaks a strong partial into its neighbours (rectangular window), which hides weak
    // partials; consumers that compare partial levels use this one. Computed on demand.
    void computeWindowedSpectrum();
    const float* windowedSpectrum() const { return windowedSpectrum_; }

    // Linear autocorrelation r[0..maxLag] of the loaded samples. Exact while
    // maxLag <= kFftSize - length() (no circular wrap).
    void autocorrelation(float* out, size_t maxLag);

private:
    PFFFT_Setup* setup_;
    float* samples_;   // kFftSize floats, aligned; zero padded
    float* spectrum_;  // kFftSize floats, aligned
    float* power_;     // kFftSize floats, aligned: power spectrum for autocorrelation
    float* inverse_;   // kFftSize floats, aligned: inverse FFT output
    float* windowed_;  // kFftSize floats, aligned: Hann-windowed copy of the samples
    float* windowedSpectrum_;  // kFftSize floats, aligned
    float* work_;      // kFftSize floats, aligned
    size_t length_ = 0;
};

}  // namespace gt::dsp
