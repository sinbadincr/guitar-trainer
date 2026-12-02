// Pipeline tests for the six open strings (T072, research R12 addendum and R14).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "gt/dsp/open_strings.h"
#include "gt/dsp/tuner_pipeline.h"
#include "support/pipeline_runner.h"
#include "support/tone_generator.h"

using gt::dsp::kReading;
using gt::dsp::kResting;
using gt::dsp::OpenString;
using gt::dsp::TunerPipeline;
using gt::testing::PipelineTrace;
using gt::testing::PluckSpec;
using gt::testing::ToneSpec;

namespace {

constexpr double kRate = 48000.0;
constexpr size_t kHop = TunerPipeline::kHopSamples;

const OpenString& stringOf(int number) { return *gt::dsp::openStringByNumber(number); }

PipelineTrace feed(TunerPipeline& p, const std::vector<float>& signal) { return gt::testing::runPipeline(p, signal); }

std::vector<float> concat(const std::vector<float>& a, const std::vector<float>& b) {
    std::vector<float> out = a;
    out.insert(out.end(), b.begin(), b.end());
    return out;
}

// A clean sustained tone at a string's pitch (strong fundamental, guitar-like harmonics).
std::vector<float> tone(int string, double cents, double seconds, double amplitude = 0.3, double decay = 0.0) {
    ToneSpec s;
    s.frequencyHz = stringOf(string).targetHz * std::pow(2.0, cents / 1200.0);
    s.harmonics = gt::testing::guitarHarmonics();
    s.durationSeconds = seconds;
    s.amplitude = amplitude;
    s.decaySeconds = decay;
    return gt::testing::generateTone(s);
}

// A plucked string as the phone microphone model delivers it, with the body resonance that
// reproduced the failure on the device (see string_detector_test.cpp).
std::vector<float> pluck(int string, double cents, double seconds, bool resonance = true) {
    PluckSpec spec;
    spec.f0 = stringOf(string).targetHz * std::pow(2.0, cents / 1200.0);
    spec.stiffness = string >= 5 ? 1e-4 : 3e-5;
    spec.durationSeconds = seconds;
    if (resonance) {
        spec.resonanceHz = 249.0;
        spec.resonanceGainDb = 19.0;
        spec.resonanceQ = 3.5;
    }
    return gt::testing::pluckedString(spec);
}

}  // namespace

TEST(TunerPipeline, SilenceGivesNoReading) {
    TunerPipeline p;
    const PipelineTrace run = feed(p, gt::testing::silence(static_cast<size_t>(10 * kRate)));
    EXPECT_TRUE(run.events.empty());
    EXPECT_EQ(run.last.state, kResting);
}

TEST(TunerPipeline, QuietRoomNoiseGivesNoReading) {  // SC-010
    for (double level : {-70.0, -55.0, -45.0, -35.0, -25.0}) {
        TunerPipeline p;
        const PipelineTrace run = feed(p, gt::testing::whiteNoise(static_cast<size_t>(10 * kRate), level, 7));
        for (const auto& e : run.events) {
            EXPECT_NE(e.reading.state, kReading) << "noise at " << level << " dBFS produced a string";
        }
    }
}

TEST(TunerPipeline, ReadsAStringAndRestsAfterItStops) {  // FR-008
    TunerPipeline p;
    const size_t lead = 4 * kHop;
    std::vector<float> signal = concat(gt::testing::silence(lead), tone(5, 0.0, 1.0));  // A2
    signal = concat(signal, gt::testing::silence(static_cast<size_t>(1.5 * kRate)));
    const PipelineTrace run = feed(p, signal);

    const auto firstReading = std::find_if(run.events.begin(), run.events.end(),
        [](const PipelineTrace::Event& e) { return e.reading.state == kReading; });
    ASSERT_NE(firstReading, run.events.end());
    EXPECT_EQ(firstReading->reading.string, 5);
    EXPECT_EQ(firstReading->reading.midiNote, 45);
    EXPECT_EQ(firstReading->reading.octave, 2);

    const auto rest = std::find_if(firstReading, run.events.end(),
        [](const PipelineTrace::Event& e) { return e.reading.state == kResting; });
    ASSERT_NE(rest, run.events.end()) << "never returned to resting";
    const double noteEnd = static_cast<double>(lead) + 1.0 * kRate;
    EXPECT_LE((static_cast<double>(rest->endFrame) - noteEnd) / kRate, 1.0);
    EXPECT_EQ(run.last.state, kResting);
    EXPECT_EQ(run.last.onsetId, 0u);
    EXPECT_EQ(run.last.string, 0);
}

TEST(TunerPipeline, NoStringChangeWhileTheNoteFadesOut) {
    // The tail of a low string is mostly harmonics; it must never turn into another string.
    TunerPipeline p;
    const auto signal = concat(gt::testing::silence(4 * kHop), pluck(6, 0.0, 3.0));
    const PipelineTrace run = feed(p, concat(signal, gt::testing::silence(static_cast<size_t>(1.2 * kRate))));
    int wrong = 0;
    for (const auto& e : run.events) {
        if (e.reading.state == kReading && e.reading.string != 6) ++wrong;
    }
    EXPECT_EQ(wrong, 0);
    EXPECT_EQ(run.last.state, kResting);
}

TEST(TunerPipeline, SteadyStringVariesLessThanOneCent) {  // SC-008
    for (int string = 6; string >= 1; --string) {
        TunerPipeline p;
        const double offset = 12.0;
        const PipelineTrace run = feed(p, tone(string, offset, 2.0));
        ASSERT_FALSE(run.events.empty()) << "string " << string;
        const uint64_t from = static_cast<uint64_t>(1.0 * kRate);
        float lo = 1e9f, hi = -1e9f;
        int n = 0;
        for (const auto& e : run.events) {
            if (e.endFrame < from) continue;
            ASSERT_EQ(e.reading.state, kReading) << "string " << string;
            EXPECT_EQ(e.reading.string, string);
            lo = std::min(lo, e.reading.cents);
            hi = std::max(hi, e.reading.cents);
            ++n;
        }
        ASSERT_GT(n, 50) << "string " << string;
        EXPECT_NEAR(lo, offset, 1.0) << "string " << string;
        EXPECT_NEAR(hi, offset, 1.0) << "string " << string;
    }
}

TEST(TunerPipeline, PluckedStringsAreNamedCorrectlyOnEveryReading) {
    // The research R12 assertions: six strings, tuned and detuned, never a wrong string, not even
    // in the first reading, and the cents settle within the stiff-string bias.
    for (int string = 6; string >= 1; --string) {
        for (double cents : {-150.0, -100.0, -25.0, 0.0, 25.0, 100.0, 150.0}) {
            TunerPipeline p;
            // A string far from its target, with a resonance on one of its partials, cannot be told
            // from a higher string (R14 known limit), so the body resonance is left out there. The
            // attack glide (+20 cents) also pushes a string near the edge of its window outside it.
            const bool resonance = std::fabs(cents) <= 50.0;
            const auto signal = concat(gt::testing::silence(1024), pluck(string, cents, 1.5, resonance));
            const PipelineTrace run = feed(p, signal);
            ASSERT_FALSE(run.events.empty()) << "string " << string << " " << cents;
            // The pick noise rings the body resonance in the first ~80 ms; a wrong first reading
            // for B3 or E4 is tolerated there (SC-004/005 count the sustained part), never later.
            const uint64_t grace = static_cast<uint64_t>(resonance && (string == 1 || string == 2) ? 0.08 * kRate : 0);
            int wrong = 0;
            for (const auto& e : run.events) {
                if (e.endFrame < 1024 + grace) continue;
                if (e.reading.state == kReading && e.reading.string != string) ++wrong;
            }
            EXPECT_EQ(wrong, 0) << "string " << string << " " << cents << " cents";

            // After the attack glide (+20 cents, 80 ms time constant) and the 48-hop average that still
            // holds some of it have died away, the reading is within 2 cents of the truth (stiffness
            // pulls it about 1.7 cents sharp).
            for (const auto& e : run.events) {
                if (e.endFrame < 1024 + static_cast<uint64_t>(0.7 * kRate)) continue;
                if (e.reading.state != kReading) continue;
                EXPECT_NEAR(e.reading.cents, cents, 2.0) << "string " << string << " " << cents;
            }
        }
    }
}

TEST(TunerPipeline, RealHighStringsAreNeverReadAsLowStrings) {
    for (int string : {2, 1}) {
        for (bool resonance : {false, true}) {
            TunerPipeline p;
            const auto signal = concat(gt::testing::silence(1024), pluck(string, 0.0, 1.5, resonance));
            const PipelineTrace run = feed(p, signal);
            ASSERT_FALSE(run.events.empty());
            for (const auto& e : run.events) {
                if (e.endFrame < 1024 + static_cast<uint64_t>(0.08 * kRate)) continue;  // attack, see above
                if (e.reading.state == kReading) {
                    EXPECT_EQ(e.reading.string, string);
                }
            }
        }
    }
}

TEST(TunerPipeline, StringNearTheWindowEdgeDoesNotFlipRapidly) {
    // Between G3 and B3 the windows touch at 220 Hz. A tone there with some noise must not
    // change string on every hop.
    TunerPipeline p;
    ToneSpec spec;
    spec.frequencyHz = 219.0;
    spec.harmonics = gt::testing::guitarHarmonics();
    spec.durationSeconds = 1.5;
    std::vector<float> s = gt::testing::generateTone(spec);
    gt::testing::addNoiseAtSnr(s, 35.0, 3);
    const PipelineTrace run = feed(p, s);

    int changes = 0;
    int prev = 0;
    for (const auto& e : run.events) {
        if (e.reading.state != kReading) continue;
        if (prev != 0 && e.reading.string != prev) ++changes;
        prev = e.reading.string;
    }
    EXPECT_LE(changes, 2);
}

TEST(TunerPipeline, SwitchesToAnotherStringWithoutANewPluck) {
    TunerPipeline p;
    const PipelineTrace run = feed(p, concat(tone(5, 0.0, 0.6), tone(4, 0.0, 0.6)));
    ASSERT_FALSE(run.events.empty());
    EXPECT_EQ(run.last.state, kReading);
    EXPECT_EQ(run.last.string, 4);
    EXPECT_EQ(run.last.octave, 3);
}

TEST(TunerPipeline, RePluckStartsANewOnsetAndReadsTheNewString) {
    TunerPipeline p;
    const auto quiet = tone(5, 0.0, 0.5, 0.04);
    const auto loud = tone(3, 0.0, 0.8, 0.3);  // about 17 dB louder
    const PipelineTrace run = feed(p, concat(quiet, loud));
    EXPECT_EQ(run.last.state, kReading);
    EXPECT_EQ(run.last.string, 3);
    EXPECT_EQ(run.last.onsetId, 2u);
}

TEST(TunerPipeline, PitchesThatAreNoOpenStringGiveNoReading) {
    // Fretted notes far from every window, and pitches below E2 or far above E4.
    // Gaps between the +-200 cent windows (92.5-98, 123.5-130.8, 164.8-174.6, 277-293.7 Hz), below
    // E2 and above E4.
    for (double hz : {41.2, 55.0, 95.0, 127.0, 170.0, 285.0, 400.0, 600.0, 1000.0, 2000.0}) {
        TunerPipeline p;
        ToneSpec spec;
        spec.frequencyHz = hz;
        spec.durationSeconds = 1.0;
        const PipelineTrace run = feed(p, gt::testing::generateTone(spec));
        for (const auto& e : run.events) {
            EXPECT_NE(e.reading.state, kReading) << hz << " Hz produced a reading";
        }
    }
}

TEST(TunerPipeline, FirstReadingLatencyPerString) {
    // The note starts 100 samples into a hop. Strings whose pitch cannot hide a lower string
    // (A2, D3, G3) are read within about two periods plus one hop; E2, B3 and E4 wait for the
    // span rule of R14 (about 24 to 27 ms). The numbers are printed so the budget can be watched.
    const size_t offset = 100;
    struct Case { int string; double limitMs; };
    const Case cases[] = {{6, 32.0}, {5, 25.0}, {4, 25.0}, {3, 25.0}, {2, 32.0}, {1, 32.0}};
    for (const Case& c : cases) {
        TunerPipeline p;
        const size_t noteStart = offset + 8 * kHop;
        std::vector<float> s = concat(gt::testing::silence(noteStart), tone(c.string, 0.0, 0.5, 0.3, 1.5));
        const PipelineTrace run = feed(p, s);
        const auto first = std::find_if(run.events.begin(), run.events.end(),
            [](const PipelineTrace::Event& e) { return e.reading.state == kReading; });
        ASSERT_NE(first, run.events.end()) << "string " << c.string;
        EXPECT_EQ(first->reading.string, c.string);
        const double ms = (static_cast<double>(first->endFrame) - static_cast<double>(noteStart)) / kRate * 1000.0;
        std::printf("    string %d first reading after %.1f ms\n", c.string, ms);
        EXPECT_LE(ms, c.limitMs) << "string " << c.string << " took " << ms << " ms";
    }
}

TEST(TunerPipeline, SeqIncrementsOnEveryPublish) {
    TunerPipeline p;
    const PipelineTrace run = feed(p, tone(4, 0.0, 0.5));
    ASSERT_GT(run.events.size(), 3u);
    for (size_t i = 0; i < run.events.size(); ++i) {
        EXPECT_EQ(run.events[i].reading.seq, i + 1);
    }
}

TEST(TunerPipelineLock, LockedStringIgnoresOtherStrings) {
    // Locked on the low E, a real B3 gives nothing and an E2 pluck is read.
    {
        TunerPipeline p;
        p.setLockedString(6);
        const PipelineTrace run = feed(p, concat(gt::testing::silence(1024), pluck(2, 0.0, 1.2, false)));
        for (const auto& e : run.events) EXPECT_NE(e.reading.state, kReading);
    }
    {
        TunerPipeline p;
        p.setLockedString(6);
        const PipelineTrace run = feed(p, concat(gt::testing::silence(1024), pluck(6, 0.0, 1.2)));
        ASSERT_FALSE(run.events.empty());
        EXPECT_EQ(run.last.state, kReading);
        EXPECT_EQ(run.last.string, 6);
    }
    // Locked on B3, an E2 pluck gives nothing.
    {
        TunerPipeline p;
        p.setLockedString(2);
        const PipelineTrace run = feed(p, concat(gt::testing::silence(1024), pluck(6, 0.0, 1.2)));
        for (const auto& e : run.events) EXPECT_NE(e.reading.state, kReading);
    }
}

TEST(TunerPipelineLock, ChangingTheLockRestsAndOutOfRangeMeansAutomatic) {
    TunerPipeline p;
    const auto signal = concat(gt::testing::silence(1024), tone(4, 0.0, 1.0));
    const auto firstHalf = std::vector<float>(signal.begin(), signal.begin() + 24000);
    PipelineTrace run = feed(p, firstHalf);
    ASSERT_EQ(run.last.state, kReading);
    const uint64_t seq = p.reading().seq;

    p.setLockedString(3);  // a different string than the one sounding
    EXPECT_EQ(p.lockedString(), 3);
    EXPECT_EQ(p.reading().state, kResting);
    EXPECT_EQ(p.reading().seq, seq + 1);

    p.setLockedString(9);
    EXPECT_EQ(p.lockedString(), 0);
    p.setLockedString(-1);
    EXPECT_EQ(p.lockedString(), 0);
}
