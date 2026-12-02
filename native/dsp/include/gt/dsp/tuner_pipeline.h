#pragma once

#include <cstddef>
#include <cstdint>

#include "gt/dsp/level_gate.h"
#include "gt/dsp/onset_detector.h"
#include "gt/dsp/pitch_reading.h"
#include "gt/dsp/spectral_frame.h"
#include "gt/dsp/stabilizer.h"
#include "gt/dsp/string_detector.h"

namespace gt::dsp {

// gate -> onset -> progressive post-onset string detection (research R14) -> stabilizer.
// Android-free: the engine feeds it hops, the host tests and gt_eval feed it synthesized or
// recorded audio (constitution Principle VI).
//
// Not thread safe; the analysis thread owns it.
class TunerPipeline {
public:
    static constexpr size_t kHopSamples = 256;  // 5.33 ms at 48 kHz

    explicit TunerPipeline(float sampleRate = 48000.0f);

    // Feeds exactly kHopSamples samples. `frameIndex` is the absolute index of the first one.
    // Returns true when a new reading was published (seq incremented).
    bool processHop(const float* hop, uint64_t frameIndex);

    const PitchReading& reading() const { return reading_; }

    // 0 = automatic, 1..6 = look at only that string (FR-029). Takes effect on the next hop and
    // returns the state machine to Detecting. Values outside 0..6 mean automatic.
    void setLockedString(int string);
    int lockedString() const { return lockedString_; }

private:
    LevelGate gate_;
    OnsetDetector onset_;
    StringDetector detector_;
    int lockedString_ = 0;
    Stabilizer stabilizer_;
    PitchReading reading_;

    float window_[SpectralFrame::kWindowSize] = {};  // most recent samples, oldest first
    size_t samplesSinceOnset_ = 0;
};

}  // namespace gt::dsp
