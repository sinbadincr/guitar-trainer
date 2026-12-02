// Tests for the open-string decision (research.md R14). The first test is the one that
// reproduces the failure seen on the reference device: the low E string read as B3.
#include <gtest/gtest.h>

#include <cmath>

#include "gt/dsp/open_strings.h"
#include "gt/dsp/string_detector.h"
#include "gt/dsp/tuner_pipeline.h"
#include "support/pipeline_runner.h"
#include "support/tone_generator.h"

using gt::dsp::kReading;
using gt::dsp::TunerPipeline;
using gt::testing::PluckSpec;

namespace {

constexpr int kLowEMidi = 40;  // E2, string 6

// The failure model: a phone microphone that removes the low end (high-pass near 180 Hz) and has a
// body resonance near 250 Hz, which is where the third harmonic of E2 falls. The resonance strength
// was chosen as the mildest one at which the pre-R14 pipeline reads the string as B3, to be close
// to the device log; real recordings (T054) have to confirm or refine it.
PluckSpec phoneMicLowE(double cents) {
    PluckSpec spec;
    spec.f0 = 82.4069 * std::pow(2.0, cents / 1200.0);
    spec.resonanceHz = 249.0;
    spec.resonanceGainDb = 19.0;
    spec.resonanceQ = 3.5;
    return spec;
}

// Every reading published while the string rings must name string 6 (MIDI 40). A reading of B3
// (59) or C4 (60) is the third harmonic of E2 mistaken for a string of its own.
void expectOnlyLowE(const gt::testing::PipelineTrace& trace, const char* what) {
    ASSERT_FALSE(trace.events.empty()) << what << ": no reading was published";
    int wrong = 0;
    int firstWrongMidi = 0;
    for (const auto& e : trace.events) {
        if (e.reading.state != kReading) continue;
        if (e.reading.midiNote != kLowEMidi) {
            if (wrong == 0) firstWrongMidi = e.reading.midiNote;
            ++wrong;
        }
    }
    EXPECT_EQ(wrong, 0) << what << ": " << wrong << " readings named another string (first: MIDI "
                        << firstWrongMidi << ")";
}

}  // namespace

// RED until the R14 detector exists (T068, T071): the pre-R14 pipeline reads this signal as B3 or
// C4 for the first hops, as it did on the device.
TEST(StringDetectorFailure, PhoneMicLowEIsNeverNamedAsAnotherString) {
    for (double cents : {0.0, 10.0, -10.0, 25.0, -25.0}) {
        const PluckSpec spec = phoneMicLowE(cents);
        TunerPipeline pipeline;
        const auto signal = gt::testing::withLeadingSilence(gt::testing::pluckedString(spec), 1024);
        const auto trace = gt::testing::runPipeline(pipeline, signal);
        expectOnlyLowE(trace, ("E2 " + std::to_string(cents) + " cents").c_str());
    }
}

TEST(StringDetectorFailure, PhoneMicLowEWithoutFundamentalIsNeverNamedAsAnotherString) {
    PluckSpec spec = phoneMicLowE(0.0);
    spec.removeFundamental = true;
    TunerPipeline pipeline;
    const auto signal = gt::testing::withLeadingSilence(gt::testing::pluckedString(spec), 1024);
    expectOnlyLowE(gt::testing::runPipeline(pipeline, signal), "E2 without fundamental");
}

// ---------------------------------------------------------------------------------------------
// The string detector itself (T068, T069)
// ---------------------------------------------------------------------------------------------
using gt::dsp::StringDetector;
using gt::dsp::StringResult;

namespace {

// A plucked string as the phone microphone model delivers it; the string's own number picks f0
// and the stiffness (R12 addendum).
PluckSpec pluckOf(int stringNumber, double cents, bool resonance) {
    const gt::dsp::OpenString& s = *gt::dsp::openStringByNumber(stringNumber);
    PluckSpec spec;
    spec.f0 = s.targetHz * std::pow(2.0, cents / 1200.0);
    spec.stiffness = stringNumber >= 5 ? 1e-4 : 3e-5;
    if (resonance) {
        spec.resonanceHz = 249.0;
        spec.resonanceGainDb = 19.0;
        spec.resonanceQ = 3.5;
    }
    return spec;
}

// The detector's answer on the window that ends `endSeconds` into the pluck.
StringResult detectOn(const PluckSpec& spec, double endSeconds, size_t span, int lock = 0) {
    PluckSpec s = spec;
    s.durationSeconds = endSeconds + 0.05;
    const std::vector<float> x = gt::testing::pluckedString(s);
    const size_t end = static_cast<size_t>(endSeconds * s.sampleRate);
    StringDetector detector(48000.0f);
    return detector.detect(x.data() + end - span, span, lock);
}

}  // namespace

TEST(StringDetector, NamesEveryStringOnTheMicrophoneModel) {
    for (bool resonance : {false, true}) {
        for (int string = 6; string >= 1; --string) {
            for (double cents : {-190.0, -100.0, -50.0, -25.0, -10.0, 0.0, 10.0, 25.0, 50.0, 100.0, 190.0}) {
                // Known limit (research R14): a string far from its target with a resonance on one of
                // its partials looks like a higher string. Checked without the resonance there.
                if (resonance && std::fabs(cents) > 50.0) continue;
                const StringResult r = detectOn(pluckOf(string, cents, resonance), 0.6, gt::dsp::SpectralFrame::kWindowSize);
                ASSERT_TRUE(r.valid) << "string " << string << " " << cents << " cents resonance " << resonance
                                     << (r.waiting ? " (waiting)" : "");
                EXPECT_EQ(r.string, string) << "string " << string << " " << cents << " cents resonance " << resonance;
                // Stiff strings: the stretched partials pull the NSDF period about 1.7 cents sharp.
                EXPECT_NEAR(r.cents, cents, 2.0) << "string " << string << " resonance " << resonance;
            }
        }
    }
}

TEST(StringDetector, SilenceAndNoiseGiveNothing) {
    StringDetector detector(48000.0f);
    const auto quiet = gt::testing::silence(1320);
    EXPECT_FALSE(detector.detect(quiet.data(), quiet.size()).valid);
    int named = 0;
    for (unsigned seed = 1; seed <= 40; ++seed) {
        const auto noise = gt::testing::whiteNoise(1320, -20.0, seed);
        if (detector.detect(noise.data(), noise.size()).valid) ++named;
    }
    EXPECT_EQ(named, 0);
}

TEST(StringDetector, ShortFrameOfLowEWaitsInsteadOfGuessing) {
    // 700 samples hold two periods of the third harmonic (194 samples) but not of E2 (582): the
    // detector must not name B3 yet.
    const StringResult r = detectOn(pluckOf(6, 0.0, true), 0.6, 700);
    EXPECT_FALSE(r.valid && r.string != 6);
    EXPECT_TRUE(r.waiting || !r.valid);
}

TEST(StringDetector, HighStringsDoNotNeedTheLongFrame) {
    // B3 and E4 could be harmonics of E2 or A2, so they wait for the long frame; G3 and D3 only
    // match a lower string more than 100 cents out of tune, so they are reported from a short one.
    const StringResult g = detectOn(pluckOf(3, 0.0, false), 0.6, 700);
    EXPECT_TRUE(g.valid);
    EXPECT_EQ(g.string, 3);
}

TEST(StringDetectorLock, LockedLowEFollowsTheMatrix) {
    const size_t span = gt::dsp::SpectralFrame::kWindowSize;
    // Locked E2: an E2 pluck is read, a real B3 is not.
    EXPECT_EQ(detectOn(pluckOf(6, 0.0, true), 0.6, span, 6).string, 6);
    EXPECT_FALSE(detectOn(pluckOf(2, 0.0, false), 0.6, span, 6).valid);
    EXPECT_FALSE(detectOn(pluckOf(2, 0.0, true), 0.6, span, 6).valid);
    // Locked B3: a B3 pluck is read, an E2 pluck is not.
    EXPECT_EQ(detectOn(pluckOf(2, 0.0, false), 0.6, span, 2).string, 2);
    EXPECT_FALSE(detectOn(pluckOf(6, 0.0, true), 0.6, span, 2).valid);
    // Locked on any string, another string is never reported.
    for (int locked = 1; locked <= 6; ++locked) {
        for (int played = 1; played <= 6; ++played) {
            const StringResult r = detectOn(pluckOf(played, 0.0, false), 0.6, span, locked);
            if (played == locked) {
                EXPECT_TRUE(r.valid) << "locked " << locked;
            } else {
                EXPECT_FALSE(r.valid && r.string != locked) << "locked " << locked << " played " << played;
            }
        }
    }
}

TEST(StringDetector, HighStringThatCouldBeAHarmonicWaits) {
    const StringResult b = detectOn(pluckOf(2, 0.0, false), 0.6, 700);
    EXPECT_FALSE(b.valid);
    EXPECT_TRUE(b.waiting);
    const StringResult e = detectOn(pluckOf(1, 0.0, false), 0.6, 700);
    EXPECT_FALSE(e.valid);
    EXPECT_TRUE(e.waiting);
}
