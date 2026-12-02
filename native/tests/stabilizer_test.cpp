#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

#include "gt/dsp/open_strings.h"
#include "gt/dsp/stabilizer.h"

using gt::dsp::kReading;
using gt::dsp::kResting;
using gt::dsp::Stabilizer;
using gt::dsp::StringResult;

namespace {

constexpr size_t kHop = 256;

StringResult hear(int string, double cents) {
    const gt::dsp::OpenString& s = *gt::dsp::openStringByNumber(string);
    StringResult r;
    r.valid = true;
    r.string = string;
    r.frequencyHz = s.targetHz * std::pow(2.0, cents / 1200.0);
    r.cents = static_cast<float>(cents);
    r.clarity = 0.97f;
    return r;
}

// Starts a reading on `string` with an onset, then runs `hops` further hops of it.
void play(Stabilizer& st, int string, double cents, int hops = 0) {
    st.update(hear(string, cents), true, true, 1, 0, kHop);
    for (int i = 0; i < hops; ++i) st.update(hear(string, cents), true, false, 1, 0, kHop);
}

}  // namespace

TEST(Stabilizer, FirstRecognisedStringIsPublishedUnsmoothed) {
    Stabilizer st(48000.0f);
    EXPECT_FALSE(st.update(StringResult{}, true, false, 0, 0, kHop));  // nothing before an onset
    EXPECT_TRUE(st.update(hear(5, 7.5), true, true, 1, 100, kHop));
    EXPECT_EQ(st.reading().state, kReading);
    EXPECT_EQ(st.reading().string, 5);
    EXPECT_EQ(st.reading().midiNote, 45);
    EXPECT_EQ(st.reading().octave, 2);
    EXPECT_FLOAT_EQ(st.reading().cents, 7.5f);
    EXPECT_EQ(st.reading().onsetId, 1u);
    EXPECT_EQ(st.reading().onsetFrame, 100u);
}

TEST(Stabilizer, CentsAreTheAverageOfTheRecentHops) {
    Stabilizer st(48000.0f);
    play(st, 4, 0.0);
    for (double c : {4.0, 4.0, 4.0, 8.0}) st.update(hear(4, c), true, false, 1, 0, kHop);
    // History is 0, 4, 4, 4, 8: the average is 4.
    EXPECT_FLOAT_EQ(st.reading().cents, 4.0f);
}

TEST(Stabilizer, ScatterAroundASteadyNoteIsSmoothedOut) {
    Stabilizer st(48000.0f);
    play(st, 5, 0.0);
    const double scatter[] = {3.0, -3.0, 2.0, -2.0, 4.0, -4.0, 1.0, -1.0};
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 60; ++i) {
        st.update(hear(5, scatter[i % 8]), true, false, 1, 0, kHop);
        if (i >= 20) {
            lo = std::min(lo, st.reading().cents);
            hi = std::max(hi, st.reading().cents);
        }
    }
    EXPECT_LT(hi - lo, 1.0f);
}

TEST(Stabilizer, ARealChangeIsFollowedWithinAFewHops) {
    Stabilizer st(48000.0f);
    play(st, 5, 0.0, 30);
    EXPECT_NEAR(st.reading().cents, 0.0f, 0.5f);
    // The string is tuned up by 20 cents: three hops later the display has restarted its average.
    for (int i = 0; i < 4; ++i) st.update(hear(5, 20.0), true, false, 1, 0, kHop);
    EXPECT_NEAR(st.reading().cents, 20.0f, 1.0f);
}

TEST(Stabilizer, InTuneIsExactlyThreeCentsWithNoHysteresis) {
    Stabilizer st(48000.0f);
    play(st, 3, 3.0);
    EXPECT_EQ(st.reading().inTune, 1);
    Stabilizer other(48000.0f);
    play(other, 3, 3.01);
    EXPECT_EQ(other.reading().inTune, 0);
    Stabilizer below(48000.0f);
    play(below, 3, -3.0);
    EXPECT_EQ(below.reading().inTune, 1);
    // Leaving the zone and returning flips immediately in both directions.
    Stabilizer st2(48000.0f);
    play(st2, 3, 2.0, 5);
    EXPECT_EQ(st2.reading().inTune, 1);
    for (int i = 0; i < 60; ++i) st2.update(hear(3, 4.0), true, false, 1, 0, kHop);  // the average catches up
    EXPECT_EQ(st2.reading().inTune, 0);
}

TEST(Stabilizer, AnotherStringNeedsThreeAgreeingHops) {
    Stabilizer st(48000.0f);
    play(st, 5, 0.0, 3);
    EXPECT_FALSE(st.update(hear(4, 0.0), true, false, 1, 0, kHop));
    EXPECT_FALSE(st.update(hear(4, 0.0), true, false, 1, 0, kHop));
    EXPECT_EQ(st.reading().string, 5);
    EXPECT_TRUE(st.update(hear(4, 0.0), true, false, 1, 0, kHop));
    EXPECT_EQ(st.reading().string, 4);
    // The count restarts when the hops disagree.
    Stabilizer st2(48000.0f);
    play(st2, 5, 0.0, 3);
    st2.update(hear(4, 0.0), true, false, 1, 0, kHop);
    st2.update(hear(3, 0.0), true, false, 1, 0, kHop);
    st2.update(hear(4, 0.0), true, false, 1, 0, kHop);
    EXPECT_EQ(st2.reading().string, 5);
}

TEST(Stabilizer, HarmonicOfTheShownStringIsIgnoredAfterTheAttack) {
    Stabilizer st(48000.0f);
    play(st, 6, 0.0, Stabilizer::kAttackHops + 2);
    // The third harmonic of E2 reads as B3; it is the tail of the same note.
    for (int i = 0; i < 20; ++i) {
        const double b3 = 1200.0 * std::log2(3.0 * gt::dsp::openStringByNumber(6)->targetHz / gt::dsp::openStringByNumber(2)->targetHz);
        st.update(hear(2, b3), true, false, 1, 0, kHop);
    }
    EXPECT_EQ(st.reading().string, 6);
}

TEST(Stabilizer, HarmonicSwitchIsAllowedDuringTheAttack) {
    // A first reading spoiled by pick noise (E4 read as E2) is corrected after 3 hops.
    Stabilizer st(48000.0f);
    play(st, 6, 0.0, 1);
    for (int i = 0; i < 3; ++i) st.update(hear(1, 0.0), true, false, 1, 0, kHop);
    EXPECT_EQ(st.reading().string, 1);
}

TEST(Stabilizer, DoesNotSwitchOnTheEdgeOfAWindow) {
    Stabilizer st(48000.0f);
    play(st, 3, 0.0, 3);
    for (int i = 0; i < 10; ++i) st.update(hear(2, -195.0), true, false, 1, 0, kHop);  // 5 cents from the edge
    EXPECT_EQ(st.reading().string, 3);
    for (int i = 0; i < 3; ++i) st.update(hear(2, -150.0), true, false, 1, 0, kHop);
    EXPECT_EQ(st.reading().string, 2);
}

TEST(Stabilizer, ANewOnsetReadsTheNewStringImmediately) {
    Stabilizer st(48000.0f);
    play(st, 5, 0.0, 5);
    EXPECT_TRUE(st.update(hear(2, 0.0), true, true, 2, 4096, kHop));
    EXPECT_EQ(st.reading().string, 2);
    EXPECT_EQ(st.reading().onsetId, 2u);
}

TEST(Stabilizer, RestsAfter300MillisecondsWithoutAString) {
    Stabilizer st(48000.0f);
    play(st, 4, 0.0, 3);
    int hops = 0;
    bool changed = false;
    while (!changed && hops < 200) {
        changed = st.update(StringResult{}, true, false, 1, 0, kHop);
        ++hops;
    }
    EXPECT_TRUE(changed);
    EXPECT_EQ(st.reading().state, kResting);
    EXPECT_EQ(st.reading().string, 0);
    EXPECT_EQ(st.reading().onsetId, 0u);
    const double seconds = hops * static_cast<double>(kHop) / 48000.0;
    EXPECT_GE(seconds, 0.300);
    EXPECT_LE(seconds, 0.320);
}

TEST(Stabilizer, AWaitingFrameDoesNotCountAsSilence) {
    Stabilizer st(48000.0f);
    play(st, 6, 0.0, 3);
    StringResult waiting;
    waiting.waiting = true;
    for (int i = 0; i < 100; ++i) EXPECT_FALSE(st.update(waiting, true, false, 1, 0, kHop));
    EXPECT_EQ(st.reading().state, kReading);
}

TEST(Stabilizer, ClosedGateCountsAsSilenceEvenWithAResult) {
    Stabilizer st(48000.0f);
    play(st, 6, 0.0, 3);
    bool changed = false;
    for (int i = 0; i < 80 && !changed; ++i) changed = st.update(hear(6, 0.0), /*gateOpen=*/false, false, 1, 0, kHop);
    EXPECT_TRUE(changed);
    EXPECT_EQ(st.reading().state, kResting);
}

TEST(Stabilizer, ResetReturnsToRestingAndKeepsTheSequence) {
    Stabilizer st(48000.0f);
    play(st, 4, 0.0, 3);
    st.reset();
    EXPECT_EQ(st.reading().state, kResting);
    EXPECT_FALSE(st.active());
    EXPECT_FALSE(st.update(hear(4, 0.0), true, false, 1, 0, kHop));  // needs a new onset
}
