#pragma once

#include <cstddef>
#include <cstdint>

#include "gt/dsp/pitch_reading.h"

namespace gt::dsp {

// What the pitch detector said about one hop, after the range check.
struct PitchCandidate {
    bool valid = false;
    float frequencyHz = 0;
    float clarity = 0;
};

// Tuner state machine and display stabilizer (data-model.md "Tuner state machine", research R6).
//
// Resting -> Detecting on an onset; Detecting -> Reading on the first confident candidate
// (published unsmoothed); Reading keeps the note unless 2 consecutive hops agree on another one,
// and reports cents as the median of the last 5 hops. After 300 ms below the keep thresholds the
// state returns to Resting. The caller sees Detecting as Resting.
class Stabilizer {
public:
    static constexpr float kShowClarity = 0.90f;
    static constexpr float kKeepClarity = 0.80f;
    static constexpr size_t kHistoryHops = 5;
    static constexpr float kRestSeconds = 0.300f;

    explicit Stabilizer(float sampleRate);

    // One call per hop. Returns true when the published reading changed.
    bool update(const PitchCandidate& candidate, bool gateOpen, bool onset, uint32_t onsetId,
                uint64_t onsetFrame, size_t hopSamples);

    // True while the detector has to run (an onset happened and we have not rested yet).
    bool active() const { return active_; }

    const PitchReading& reading() const { return reading_; }

private:
    void accept(const PitchCandidate& candidate, bool resetHistory);
    void rest();
    float medianCents() const;

    size_t restSamples_;
    PitchReading reading_;
    bool active_ = false;          // Detecting or Reading
    bool awaitingFirst_ = false;   // an onset happened, no confident reading yet
    size_t belowSamples_ = 0;
    int pendingNote_ = -1;
    int pendingCount_ = 0;
    float history_[kHistoryHops] = {};
    size_t historyCount_ = 0;
    size_t historyHead_ = 0;
    uint32_t onsetId_ = 0;
    uint64_t onsetFrame_ = 0;
};

}  // namespace gt::dsp
