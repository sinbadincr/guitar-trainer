#pragma once

#include <cstdint>
#include <type_traits>

namespace gt::dsp {

enum ReadingState : int32_t {
    kResting = 0,
    kReading = 1,
};

// data-model.md "PitchReading". Plain data so it can travel through a Seqlock.
// When state is kResting every field except seq is zero.
struct PitchReading {
    uint64_t seq = 0;          // increments on every publish (set by TunerPipeline)
    uint64_t onsetFrame = 0;   // absolute frame index of the hop that started the onset
    float frequencyHz = 0;
    float cents = 0;           // from the string's target, [-200, +200]
    float clarity = 0;         // MPM peak height, 0..1
    int32_t state = kResting;
    int32_t midiNote = 0;      // the string's note: 40, 45, 50, 55, 59 or 64
    int32_t octave = 0;
    uint32_t onsetId = 0;      // 0 when resting
    int32_t inTune = 0;        // |cents| <= 3
    int32_t string = 0;        // 6 .. 1, 0 when resting
};

static_assert(std::is_trivially_copyable_v<PitchReading>);

}  // namespace gt::dsp
