#include "gt/dsp/note_mapper.h"

#include <cmath>

namespace gt::dsp {

namespace {
// Rounding noise from 2^(c/1200) round trips must not push an exact 3-cent note out of tune.
constexpr double kCentsTolerance = 1e-6;

const char* const kNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
}  // namespace

NoteInfo mapFrequency(double hz) {
    const double m = 69.0 + 12.0 * std::log2(hz / 440.0);
    const int n = static_cast<int>(std::floor(m + 0.5));
    const double cents = 100.0 * (m - n);

    NoteInfo info;
    info.midiNote = n;
    info.pitchClass = ((n % 12) + 12) % 12;
    info.octave = static_cast<int>(std::floor(n / 12.0)) - 1;
    info.cents = static_cast<float>(cents);
    info.inTune = std::fabs(cents) <= kInTuneCents + kCentsTolerance;
    return info;
}

const char* pitchClassName(int pitchClass) {
    return kNames[((pitchClass % 12) + 12) % 12];
}

}  // namespace gt::dsp
