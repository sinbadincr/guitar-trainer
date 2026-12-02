#pragma once

namespace gt::dsp {

// 12-TET with A4 = 440 Hz (research R7). In tune means within this many cents.
constexpr double kInTuneCents = 3.0;

struct NoteInfo {
    int midiNote;     // nearest note, ties go to the higher note
    int pitchClass;   // 0 = C ... 11 = B
    int octave;       // scientific pitch notation, A4 = octave 4
    float cents;      // [-50, +50)
    bool inTune;
};

// `hz` must be positive.
NoteInfo mapFrequency(double hz);

// Sharp names only: "C", "C#", ... "B". Index is `midiNote % 12`.
const char* pitchClassName(int pitchClass);

}  // namespace gt::dsp
