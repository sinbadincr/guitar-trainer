#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "gt/dsp/mpm_pitch.h"
#include "support/tone_generator.h"

using gt::dsp::MpmPitch;
using gt::dsp::SpectralFrame;
using gt::testing::ToneSpec;

namespace {

double centsError(double measured, double expected) {
    return 1200.0 * std::log2(measured / expected);
}

// Analyses a full 1200-sample window taken after the start-up of the tone.
double measure(MpmPitch& mpm, const ToneSpec& spec, float* clarity = nullptr) {
    ToneSpec s = spec;
    s.durationSeconds = 0.1;
    const std::vector<float> tone = gt::testing::generateTone(s);
    const auto r = mpm.detect(tone.data() + 500, SpectralFrame::kWindowSize);
    if (!r.valid) return -1.0;
    if (clarity != nullptr) *clarity = r.clarity;
    return r.frequencyHz;
}

}  // namespace

TEST(MpmPitch, EverySemitoneE2ToE6WithinOneCent) {
    MpmPitch mpm(48000.0f);
    const double offsets[] = {0.0, -25.0, -10.0, 10.0, 25.0};
    for (int harmonic = 0; harmonic < 2; ++harmonic) {
        for (int midi = 40; midi <= 88; ++midi) {
            for (double c : offsets) {
                ToneSpec spec;
                spec.frequencyHz = gt::testing::midiToHz(midi, c);
                if (harmonic) spec.harmonics = gt::testing::guitarHarmonics();
                const double f = measure(mpm, spec);
                ASSERT_GT(f, 0.0) << "no pitch for midi " << midi << " cents " << c;
                EXPECT_LE(std::fabs(centsError(f, spec.frequencyHz)), 1.0)
                    << "midi " << midi << " offset " << c << " harmonic " << harmonic
                    << " measured " << f << " expected " << spec.frequencyHz;
            }
        }
    }
}

TEST(MpmPitch, NoOctaveErrorsOnHarmonicRichTones) {
    MpmPitch mpm(48000.0f);
    for (int midi = 40; midi <= 88; ++midi) {
        ToneSpec spec;
        spec.frequencyHz = gt::testing::midiToHz(midi);
        // Strong upper partials, weak fundamental: the classic octave-error trap.
        spec.harmonics = {1.2, 1.0, 0.8, 0.5};
        const double f = measure(mpm, spec);
        ASSERT_GT(f, 0.0) << "midi " << midi;
        EXPECT_NEAR(f / spec.frequencyHz, 1.0, 0.01) << "midi " << midi << " measured " << f;
    }
}

TEST(MpmPitch, DecayingToneStillMeasuresWithinOneCent) {
    MpmPitch mpm(48000.0f);
    for (int midi : {40, 52, 64, 76, 88}) {
        ToneSpec spec;
        spec.frequencyHz = gt::testing::midiToHz(midi, 7.0);
        spec.harmonics = gt::testing::guitarHarmonics();
        spec.decaySeconds = 0.4;
        const double f = measure(mpm, spec);
        ASSERT_GT(f, 0.0);
        EXPECT_LE(std::fabs(centsError(f, spec.frequencyHz)), 1.0) << "midi " << midi;
    }
}

TEST(MpmPitch, ClarityIsHighForCleanTones) {
    MpmPitch mpm(48000.0f);
    ToneSpec spec;
    spec.frequencyHz = 220.0;
    spec.harmonics = gt::testing::guitarHarmonics();
    float clarity = 0.0f;
    ASSERT_GT(measure(mpm, spec, &clarity), 0.0);
    EXPECT_GT(clarity, 0.95f);
    EXPECT_LE(clarity, 1.0f);
}

TEST(MpmPitch, FailsGracefullyOnNoiseAndSilence) {
    MpmPitch mpm(48000.0f);
    const auto quiet = gt::testing::silence(SpectralFrame::kWindowSize);
    EXPECT_FALSE(mpm.detect(quiet.data(), quiet.size()).valid);

    int confident = 0;
    for (unsigned seed = 1; seed <= 50; ++seed) {
        const auto noise = gt::testing::whiteNoise(SpectralFrame::kWindowSize, -20.0, seed);
        const auto r = mpm.detect(noise.data(), noise.size());
        if (r.valid && r.clarity >= 0.90f) ++confident;
    }
    EXPECT_EQ(confident, 0);
}

TEST(MpmPitch, ShortFrameResolvesHighNotesButNotLowOnes) {
    MpmPitch mpm(48000.0f);
    // 256 samples hold two periods of E5 (period 72.7) but not of A2.
    ToneSpec high;
    high.frequencyHz = gt::testing::midiToHz(76);
    high.durationSeconds = 0.05;
    const auto hi = gt::testing::generateTone(high);
    const auto rh = mpm.detect(hi.data(), 256);
    ASSERT_TRUE(rh.valid);
    EXPECT_LE(std::fabs(centsError(rh.frequencyHz, high.frequencyHz)), 1.0);

    ToneSpec low;
    low.frequencyHz = gt::testing::midiToHz(45);
    low.durationSeconds = 0.05;
    const auto lo = gt::testing::generateTone(low);
    EXPECT_FALSE(mpm.detect(lo.data(), 256).valid);
}
