#pragma once

#include <cstddef>
#include <cstdint>

#include "gt/dsp/pitch_reading.h"
#include "gt/dsp/string_detector.h"

namespace gt::dsp {

// Tuner state machine and display stabilizer keyed by string (data-model.md "Tuner state machine",
// research R6 and R14).
//
// Resting -> Detecting on an onset; Detecting -> Reading on the first recognised string (published
// unsmoothed). While Reading:
//  - a different string is accepted only after 3 consecutive hops agree on it, except for the
//    first reading after an onset;
//  - after the attack (about 107 ms), within one onset a string that is a harmonic of the current
//    one (frequency ratio m or 1/m, m = 2..5, within 35 cents) is ignored: it is the tail of the
//    same note, not a new string;
//  - a string whose window edge is within 15 cents of the reading is not accepted as a switch;
//  - cents are the average of the last 48 hops (about 0.25 s of steady note), restarting from the
//    latest hops when the reading moves more than 8 cents away for 3 hops in a row.
// After 300 ms without a recognised string the state returns to Resting. A frame that is "waiting"
// (too short to tell a string from the harmonic of a lower one) neither counts as silence nor
// changes the reading. The in-tune rule is exactly |cents| <= 3 with no hysteresis (FR-006).
class Stabilizer {
public:
    // A steady note is shown as the average of up to this many hops. The measured noise floor puts
    // about 3 cents of scatter on one hop's estimate (research R12 addendum 2), and consecutive hops
    // share 80 percent of their samples, so a long average is needed to bring the error down.
    static constexpr size_t kHistoryHops = 48;
    // A reading that stays this far from the average for kRetuneHops hops in a row is a real change
    // (a peg being turned, a bend): the average restarts from the latest hops.
    static constexpr float kRetuneCents = 8.0f;
    static constexpr int kRetuneHops = 3;
    static constexpr int kSwitchHops = 3;
    static constexpr float kRestSeconds = 0.300f;
    static constexpr double kHarmonicToleranceCents = 35.0;
    static constexpr double kEdgeHysteresisCents = 15.0;
    // The harmonic block applies only after the attack: the first reading of a pluck can be
    // spoiled by pick noise ringing a body resonance, and must be correctable; the tail flips the
    // block exists for happen later.
    static constexpr size_t kAttackHops = 20;  // about 107 ms

    explicit Stabilizer(float sampleRate);

    // One call per hop. Returns true when the published reading changed.
    bool update(const StringResult& candidate, bool gateOpen, bool onset, uint32_t onsetId,
                uint64_t onsetFrame, size_t hopSamples);

    // Back to Resting without publishing history (a lock change or a restart).
    void reset();

    // True while the detector has to run (an onset happened and we have not rested yet).
    bool active() const { return active_; }

    const PitchReading& reading() const { return reading_; }

private:
    void accept(const StringResult& candidate, bool resetHistory);
    bool harmonicOfCurrent(const StringResult& candidate) const;
    void rest();
    float averageCents() const;

    size_t restSamples_;
    PitchReading reading_;
    bool active_ = false;          // Detecting or Reading
    bool awaitingFirst_ = false;   // an onset happened, no recognised string yet
    size_t belowSamples_ = 0;
    int pendingString_ = 0;
    int pendingCount_ = 0;
    float history_[kHistoryHops] = {};
    size_t historyCount_ = 0;
    size_t historyHead_ = 0;
    int retuneCount_ = 0;
    uint32_t onsetId_ = 0;
    uint64_t onsetFrame_ = 0;
    size_t hopsSinceOnset_ = 0;
};

}  // namespace gt::dsp
