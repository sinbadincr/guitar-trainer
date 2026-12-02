#pragma once

#include <cstddef>

namespace gt::dsp {

// The six open strings of a standard-tuned guitar, A4 = 440 Hz (data-model.md "OpenString").
// String numbers follow guitar convention: 6 is the low E, 1 is the high E.
struct OpenString {
    int number;            // 6 .. 1
    const char* name;      // sharp notation without octave ("E", "A", ...)
    int octave;            // scientific pitch notation
    int midiNote;          // 40, 45, 50, 55, 59, 64
    double targetHz;
};

constexpr size_t kOpenStringCount = 6;

// A string is recognised within this many cents of its target (FR-003).
constexpr double kRecognitionWindowCents = 200.0;

// Index 0 is the lowest string (string 6), index 5 the highest (string 1).
const OpenString& openStringAt(size_t index);

// Looks a string up by its number (6 .. 1); returns nullptr for any other value.
const OpenString* openStringByNumber(int number);

struct StringMatch {
    int string = 0;       // 6 .. 1, or 0 when no string is within the window
    float cents = 0.0f;   // deviation from that string's target, -200 .. +200
};

// The string whose target is nearest to `hz`, if it is within the recognition window. A pitch
// exactly between two windows' edges goes to the lower string. `hz` must be positive.
StringMatch nearestString(double hz);

// Cents from a string's target: 1200 * log2(hz / target).
double centsFromTarget(const OpenString& string, double hz);

struct LagRange {
    double minLag;  // samples, the string's highest pitch (+200 cents)
    double maxLag;  // samples, the string's lowest pitch (-200 cents)
};

// The autocorrelation lags at which this string's period can appear.
LagRange lagRange(const OpenString& string, double sampleRate);

}  // namespace gt::dsp
