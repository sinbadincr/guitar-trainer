#include <gtest/gtest.h>

#include <cmath>

#include "gt/dsp/open_strings.h"

using namespace gt::dsp;

TEST(OpenStrings, TableMatchesStandardTuning) {
    const double expectedHz[6] = {82.41, 110.00, 146.83, 196.00, 246.94, 329.63};
    const int expectedMidi[6] = {40, 45, 50, 55, 59, 64};
    const char* expectedName[6] = {"E", "A", "D", "G", "B", "E"};
    const int expectedOctave[6] = {2, 2, 3, 3, 3, 4};
    for (size_t i = 0; i < kOpenStringCount; ++i) {
        const OpenString& s = openStringAt(i);
        EXPECT_EQ(s.number, static_cast<int>(6 - i));
        EXPECT_EQ(s.midiNote, expectedMidi[i]);
        EXPECT_STREQ(s.name, expectedName[i]);
        EXPECT_EQ(s.octave, expectedOctave[i]);
        EXPECT_NEAR(s.targetHz, expectedHz[i], 0.01);
    }
}

TEST(OpenStrings, LookupByNumber) {
    ASSERT_NE(openStringByNumber(6), nullptr);
    EXPECT_EQ(openStringByNumber(6)->midiNote, 40);
    EXPECT_EQ(openStringByNumber(1)->midiNote, 64);
    EXPECT_EQ(openStringByNumber(0), nullptr);
    EXPECT_EQ(openStringByNumber(7), nullptr);
}

TEST(OpenStrings, NearestStringReportsCentsFromTarget) {
    for (size_t i = 0; i < kOpenStringCount; ++i) {
        const OpenString& s = openStringAt(i);
        for (double offset : {-190.0, -50.0, -10.0, 0.0, 10.0, 25.0, 100.0, 190.0}) {
            const double hz = s.targetHz * std::pow(2.0, offset / 1200.0);
            const StringMatch m = nearestString(hz);
            EXPECT_EQ(m.string, s.number) << "string " << s.number << " offset " << offset;
            EXPECT_NEAR(m.cents, offset, 0.01);
        }
    }
}

TEST(OpenStrings, OutsideEveryWindowGivesNoString) {
    // Halfway between A2 and D3 is far outside both windows.
    EXPECT_EQ(nearestString(std::sqrt(110.0 * 146.83)).string, 0);
    // A fretted B2 (123.47 Hz) is 200 cents above A2: the edge of A2's window, then past it.
    EXPECT_EQ(nearestString(130.0).string, 0);
    EXPECT_EQ(nearestString(40.0).string, 0);
    EXPECT_EQ(nearestString(1000.0).string, 0);
}

TEST(OpenStrings, WindowsTouchAtG3AndB3ButNeverOverlap) {
    const double g3 = openStringByNumber(3)->targetHz;
    const double b3 = openStringByNumber(2)->targetHz;
    // G3 + 200 cents and B3 - 200 cents are the same pitch: 400 cents apart.
    EXPECT_NEAR(g3 * std::pow(2.0, 200.0 / 1200.0), b3 * std::pow(2.0, -200.0 / 1200.0), 1e-3);
    EXPECT_EQ(nearestString(219.9).string, 3);
    EXPECT_EQ(nearestString(220.1).string, 2);
    // Exactly on the shared edge the lower string wins.
    EXPECT_EQ(nearestString(g3 * std::pow(2.0, 200.0 / 1200.0)).string, 3);
}

TEST(OpenStrings, LagRangesCoverTheWindows) {
    const double expectedMin[6] = {519, 389, 291, 218, 173, 130};
    const double expectedMax[6] = {654, 490, 367, 275, 218, 163};
    for (size_t i = 0; i < kOpenStringCount; ++i) {
        const LagRange r = lagRange(openStringAt(i), 48000.0);
        EXPECT_NEAR(r.minLag, expectedMin[i], 1.0) << "string " << openStringAt(i).number;
        EXPECT_NEAR(r.maxLag, expectedMax[i], 1.0) << "string " << openStringAt(i).number;
        EXPECT_LT(r.minLag, r.maxLag);
    }
}
