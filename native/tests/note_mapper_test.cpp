#include <gtest/gtest.h>

#include <cmath>
#include <string>

#include "gt/dsp/note_mapper.h"
#include "support/tone_generator.h"

using gt::dsp::mapFrequency;
using gt::dsp::pitchClassName;
using gt::testing::midiToHz;

TEST(NoteMapper, A4Is440) {
    const auto n = mapFrequency(440.0);
    EXPECT_EQ(n.midiNote, 69);
    EXPECT_EQ(n.octave, 4);
    EXPECT_STREQ(pitchClassName(n.pitchClass), "A");
    EXPECT_NEAR(n.cents, 0.0f, 1e-4f);
    EXPECT_TRUE(n.inTune);
}

TEST(NoteMapper, RangeBoundariesE2AndE6) {
    const auto low = mapFrequency(82.4069);
    EXPECT_EQ(low.midiNote, 40);
    EXPECT_EQ(low.octave, 2);
    EXPECT_STREQ(pitchClassName(low.pitchClass), "E");

    const auto high = mapFrequency(1318.51);
    EXPECT_EQ(high.midiNote, 88);
    EXPECT_EQ(high.octave, 6);
    EXPECT_STREQ(pitchClassName(high.pitchClass), "E");
}

TEST(NoteMapper, TieGoesToTheHigherNote) {
    // Exactly halfway between A4 and A#4.
    const auto n = mapFrequency(midiToHz(69, 50.0));
    EXPECT_EQ(n.midiNote, 70);
    EXPECT_NEAR(n.cents, -50.0f, 1e-3f);
    // Just below the midpoint stays on A4.
    const auto below = mapFrequency(midiToHz(69, 49.9));
    EXPECT_EQ(below.midiNote, 69);
}

TEST(NoteMapper, CentsAreSignedAndWithinHalfSemitone) {
    EXPECT_NEAR(mapFrequency(midiToHz(57, 20.0)).cents, 20.0f, 1e-2f);
    EXPECT_NEAR(mapFrequency(midiToHz(57, -20.0)).cents, -20.0f, 1e-2f);
    for (int midi = 40; midi <= 88; ++midi) {
        for (double c = -49.5; c <= 49.5; c += 7.0) {
            const auto n = mapFrequency(midiToHz(midi, c));
            EXPECT_EQ(n.midiNote, midi);
            EXPECT_GE(n.cents, -50.0f);
            EXPECT_LT(n.cents, 50.0f);
        }
    }
}

TEST(NoteMapper, UsesSharpNames) {
    const char* expected[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    for (int i = 0; i < 12; ++i) EXPECT_STREQ(pitchClassName(i), expected[i]);
    EXPECT_STREQ(pitchClassName(mapFrequency(midiToHz(61)).pitchClass), "C#");
}

TEST(NoteMapper, OctaveNumbering) {
    EXPECT_EQ(mapFrequency(midiToHz(60)).octave, 4);   // C4
    EXPECT_EQ(mapFrequency(midiToHz(59)).octave, 3);   // B3
    EXPECT_EQ(mapFrequency(midiToHz(72)).octave, 5);   // C5
    EXPECT_EQ(mapFrequency(midiToHz(40)).octave, 2);   // E2
}

TEST(NoteMapper, InTuneAtExactlyThreeCents) {
    EXPECT_TRUE(mapFrequency(midiToHz(69, 3.0)).inTune);
    EXPECT_TRUE(mapFrequency(midiToHz(69, -3.0)).inTune);
    EXPECT_FALSE(mapFrequency(midiToHz(69, 3.05)).inTune);
    EXPECT_FALSE(mapFrequency(midiToHz(69, -3.05)).inTune);
}
