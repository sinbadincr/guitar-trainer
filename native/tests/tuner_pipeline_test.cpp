#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "gt/dsp/tuner_pipeline.h"
#include "support/tone_generator.h"

using gt::dsp::kReading;
using gt::dsp::kResting;
using gt::dsp::TunerPipeline;
using gt::testing::ToneSpec;

namespace {

constexpr double kRate = 48000.0;
constexpr size_t kHop = TunerPipeline::kHopSamples;

// Runs a pipeline over a signal one hop at a time and records what it published.
struct Trace {
    struct Event {
        uint64_t endFrame;  // frame after the last sample of the hop that produced it
        gt::dsp::PitchReading reading;
    };
    std::vector<Event> events;
    gt::dsp::PitchReading last;
    uint64_t frames = 0;
};

Trace feed(TunerPipeline& p, const std::vector<float>& signal) {
    Trace run;
    for (size_t pos = 0; pos + kHop <= signal.size(); pos += kHop) {
        if (p.processHop(signal.data() + pos, run.frames)) {
            run.events.push_back({run.frames + kHop, p.reading()});
        }
        run.frames += kHop;
    }
    run.last = p.reading();
    return run;
}

std::vector<float> concat(const std::vector<float>& a, const std::vector<float>& b) {
    std::vector<float> out = a;
    out.insert(out.end(), b.begin(), b.end());
    return out;
}

std::vector<float> note(int midi, double cents, double seconds, bool decay = false) {
    ToneSpec s;
    s.frequencyHz = gt::testing::midiToHz(midi, cents);
    s.harmonics = gt::testing::guitarHarmonics();
    s.durationSeconds = seconds;
    s.decaySeconds = decay ? 1.5 : 0.0;
    return gt::testing::generateTone(s);
}

}  // namespace

TEST(TunerPipeline, SilenceGivesNoReading) {
    TunerPipeline p;
    const Trace run = feed(p, gt::testing::silence(static_cast<size_t>(10 * kRate)));
    EXPECT_TRUE(run.events.empty());
    EXPECT_EQ(run.last.state, kResting);
}

TEST(TunerPipeline, QuietRoomNoiseGivesNoReading) {  // SC-010
    for (double level : {-70.0, -55.0, -45.0, -35.0, -25.0}) {
        TunerPipeline p;
        const Trace run = feed(p, gt::testing::whiteNoise(static_cast<size_t>(10 * kRate), level, 7));
        for (const auto& e : run.events) {
            EXPECT_NE(e.reading.state, kReading) << "noise at " << level << " dBFS produced a note";
        }
    }
}

TEST(TunerPipeline, ReadsANoteAndRestsAfterItStops) {  // FR-008
    TunerPipeline p;
    const size_t lead = 4 * kHop;
    std::vector<float> signal = concat(gt::testing::silence(lead), note(45, 0.0, 1.0));  // A2
    signal = concat(signal, gt::testing::silence(static_cast<size_t>(1.5 * kRate)));
    const Trace run = feed(p, signal);

    ASSERT_FALSE(run.events.empty());
    const auto firstReading = std::find_if(run.events.begin(), run.events.end(),
        [](const Trace::Event& e) { return e.reading.state == kReading; });
    ASSERT_NE(firstReading, run.events.end());
    EXPECT_EQ(firstReading->reading.midiNote, 45);
    EXPECT_EQ(firstReading->reading.octave, 2);

    const auto rest = std::find_if(firstReading, run.events.end(),
        [](const Trace::Event& e) { return e.reading.state == kResting; });
    ASSERT_NE(rest, run.events.end()) << "never returned to resting";
    const double noteEnd = static_cast<double>(lead) + 1.0 * kRate;
    EXPECT_LE((static_cast<double>(rest->endFrame) - noteEnd) / kRate, 1.0);
    EXPECT_EQ(run.last.state, kResting);
    EXPECT_EQ(run.last.onsetId, 0u);
}

TEST(TunerPipeline, SteadyNoteVariesLessThanOneCent) {  // SC-008
    for (int midi : {40, 57, 69, 83}) {
        TunerPipeline p;
        const double offset = 12.0;
        const Trace run = feed(p, note(midi, offset, 2.0));
        ASSERT_FALSE(run.events.empty());
        // Look at the last second only; the start is covered by the latency test.
        const uint64_t from = static_cast<uint64_t>(1.0 * kRate);
        float lo = 1e9f, hi = -1e9f;
        int n = 0;
        for (const auto& e : run.events) {
            if (e.endFrame < from) continue;
            ASSERT_EQ(e.reading.state, kReading);
            EXPECT_EQ(e.reading.midiNote, midi);
            lo = std::min(lo, e.reading.cents);
            hi = std::max(hi, e.reading.cents);
            ++n;
        }
        ASSERT_GT(n, 50);
        EXPECT_NEAR(lo, offset, 1.0) << "midi " << midi;
        EXPECT_NEAR(hi, offset, 1.0) << "midi " << midi;
    }
}

TEST(TunerPipeline, NoteNearTheHalfwayPointDoesNotFlipRapidly) {
    TunerPipeline p;
    std::vector<float> s = note(57, 49.7, 1.5);
    gt::testing::addNoiseAtSnr(s, 35.0, 3);
    const Trace run = feed(p, s);

    int changes = 0;
    int prev = -1;
    for (const auto& e : run.events) {
        if (e.reading.state != kReading) continue;
        if (prev != -1 && e.reading.midiNote != prev) ++changes;
        prev = e.reading.midiNote;
    }
    // 1.5 s is about 280 hops; a flicker would change the note on many of them.
    EXPECT_LE(changes, 4);
}

TEST(TunerPipeline, SwitchesToANewNoteWithoutANewPluck) {
    // A slide or hammer-on: same level, new pitch. The 2-hop rule applies.
    TunerPipeline p;
    const Trace run = feed(p, concat(note(40, 0.0, 0.6), note(52, 0.0, 0.6)));
    ASSERT_FALSE(run.events.empty());
    EXPECT_EQ(run.last.state, kReading);
    EXPECT_EQ(run.last.midiNote, 52);
    EXPECT_EQ(run.last.octave, 3);
}

TEST(TunerPipeline, RePluckStartsANewOnsetAndReadsImmediately) {
    TunerPipeline p;
    ToneSpec quiet;
    quiet.frequencyHz = gt::testing::midiToHz(45);
    quiet.harmonics = gt::testing::guitarHarmonics();
    quiet.amplitude = 0.04;
    quiet.durationSeconds = 0.5;
    ToneSpec loud = quiet;
    loud.frequencyHz = gt::testing::midiToHz(57);
    loud.amplitude = 0.3;  // about 17 dB louder
    const Trace run = feed(p, concat(gt::testing::generateTone(quiet), gt::testing::generateTone(loud)));
    EXPECT_EQ(run.last.state, kReading);
    EXPECT_EQ(run.last.midiNote, 57);
    EXPECT_EQ(run.last.onsetId, 2u);
}

TEST(TunerPipeline, OutOfRangeNotesGiveNoReading) {
    // E1 (41 Hz) is below the guitar range; a 2 kHz tone is above it.
    for (double hz : {41.2, 55.0, 1500.0, 2000.0, 3000.0}) {
        TunerPipeline p;
        ToneSpec spec;
        spec.frequencyHz = hz;
        spec.durationSeconds = 1.0;
        const Trace run = feed(p, gt::testing::generateTone(spec));
        for (const auto& e : run.events) {
            EXPECT_NE(e.reading.state, kReading) << hz << " Hz produced a reading";
        }
    }
}

TEST(TunerPipeline, FirstReadingLatency) {
    // The note starts 100 samples into a hop. Latency is counted from the first note sample to
    // the end of the hop that publishes: E2 within 25 ms, E4 and above within 10 ms.
    const size_t offset = 100;
    struct Case { int midi; double limitMs; };
    const Case cases[] = {{40, 25.0}, {43, 25.0}, {52, 25.0}, {64, 10.0}, {69, 10.0}, {76, 10.0},
                          {88, 10.0}};
    for (const Case& c : cases) {
        TunerPipeline p;
        std::vector<float> s = concat(gt::testing::silence(offset + 8 * kHop), note(c.midi, 0.0, 0.5, true));
        const size_t noteStart = offset + 8 * kHop;
        const Trace run = feed(p, s);
        const auto first = std::find_if(run.events.begin(), run.events.end(),
            [](const Trace::Event& e) { return e.reading.state == kReading; });
        ASSERT_NE(first, run.events.end()) << "midi " << c.midi;
        EXPECT_EQ(first->reading.midiNote, c.midi);
        const double ms = (static_cast<double>(first->endFrame) - static_cast<double>(noteStart)) / kRate * 1000.0;
        EXPECT_LE(ms, c.limitMs) << "midi " << c.midi << " took " << ms << " ms";
    }
}

TEST(TunerPipeline, SeqIncrementsOnEveryPublish) {
    TunerPipeline p;
    const Trace run = feed(p, note(57, 0.0, 0.5));
    ASSERT_GT(run.events.size(), 3u);
    for (size_t i = 0; i < run.events.size(); ++i) {
        EXPECT_EQ(run.events[i].reading.seq, i + 1);
    }
}
