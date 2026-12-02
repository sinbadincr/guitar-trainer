#include "gt/dsp/open_strings.h"

#include <cmath>

namespace gt::dsp {

namespace {

double midiToHz(int midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12.0); }

const OpenString kStrings[kOpenStringCount] = {
    {6, "E", 2, 40, midiToHz(40)},
    {5, "A", 2, 45, midiToHz(45)},
    {4, "D", 3, 50, midiToHz(50)},
    {3, "G", 3, 55, midiToHz(55)},
    {2, "B", 3, 59, midiToHz(59)},
    {1, "E", 4, 64, midiToHz(64)},
};

}  // namespace

const OpenString& openStringAt(size_t index) { return kStrings[index]; }

const OpenString* openStringByNumber(int number) {
    if (number < 1 || number > 6) return nullptr;
    return &kStrings[6 - number];
}

double centsFromTarget(const OpenString& string, double hz) {
    return 1200.0 * std::log2(hz / string.targetHz);
}

StringMatch nearestString(double hz) {
    StringMatch best;
    double bestAbs = kRecognitionWindowCents + 1e-9;
    // Low to high, and only a strictly smaller distance replaces: ties go to the lower string.
    for (size_t i = 0; i < kOpenStringCount; ++i) {
        const double cents = centsFromTarget(kStrings[i], hz);
        const double distance = std::fabs(cents);
        if (distance < bestAbs) {
            bestAbs = distance;
            best.string = kStrings[i].number;
            best.cents = static_cast<float>(cents);
        }
    }
    return best;
}

LagRange lagRange(const OpenString& string, double sampleRate) {
    const double window = std::pow(2.0, kRecognitionWindowCents / 1200.0);
    return {sampleRate / (string.targetHz * window), sampleRate / (string.targetHz / window)};
}

}  // namespace gt::dsp
