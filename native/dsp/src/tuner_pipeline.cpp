#include "gt/dsp/tuner_pipeline.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gt::dsp {

namespace {

// Index of the first sample of `hop` that belongs to the new note. An onset is detected per hop,
// but the note usually starts part-way through it; the leading samples would drag the
// detector's clarity down. A new note out of silence starts at the first sample above 10% of
// the hop's peak; a re-pluck over a sounding note needs a higher bar to skip the old tail.
size_t attackStart(const float* hop, size_t count, bool fromSilence) {
    float peak = 0.0f;
    for (size_t i = 0; i < count; ++i) peak = std::max(peak, std::fabs(hop[i]));
    const float bar = peak * (fromSilence ? 0.10f : 0.50f);
    for (size_t i = 0; i < count; ++i) {
        if (std::fabs(hop[i]) >= bar) return i;
    }
    return 0;
}

constexpr float kE2Hz = 82.4069f;
constexpr float kE6Hz = 1318.51f;
}  // namespace

TunerPipeline::TunerPipeline(float sampleRate)
    : sampleRate_(sampleRate),
      minHz_(kE2Hz * std::pow(2.0f, -50.0f / 1200.0f)),
      maxHz_(kE6Hz * std::pow(2.0f, 50.0f / 1200.0f)),
      mpm_(sampleRate),
      stabilizer_(sampleRate) {}

bool TunerPipeline::processHop(const float* hop, uint64_t frameIndex) {
    // Slide the analysis window by one hop.
    constexpr size_t kWindow = SpectralFrame::kWindowSize;
    std::memmove(window_, window_ + kHopSamples, (kWindow - kHopSamples) * sizeof(float));
    std::memcpy(window_ + kWindow - kHopSamples, hop, kHopSamples * sizeof(float));

    const float levelDb = rmsDbfs(hop, kHopSamples);
    const bool wasOpen = gate_.isOpen();
    const bool open = gate_.update(levelDb);
    const bool onset = onset_.update(levelDb, open, open && !wasOpen);

    uint64_t onsetFrame = frameIndex;
    if (onset) {
        // Only the part of the onset hop from the attack on belongs to the post-onset span.
        const size_t start = attackStart(hop, kHopSamples, /*fromSilence=*/!wasOpen);
        samplesSinceOnset_ = kHopSamples - start;
        onsetFrame = frameIndex + start;
    } else {
        samplesSinceOnset_ = std::min(samplesSinceOnset_ + kHopSamples, kWindow);
    }

    // Detection runs on the post-onset samples only, so the attack of a new note is never
    // mixed with the decay of the previous one. The span grows by one hop at a time until it
    // fills the analysis window.
    PitchCandidate candidate;
    if ((open && stabilizer_.active()) || onset) {
        const size_t span = std::min(samplesSinceOnset_, kWindow);
        const MpmResult r = mpm_.detect(window_ + kWindow - span, span);
        if (r.valid && r.frequencyHz >= minHz_ && r.frequencyHz <= maxHz_) {
            candidate.valid = true;
            candidate.frequencyHz = r.frequencyHz;
            candidate.clarity = r.clarity;
        }
    }

    const bool changed = stabilizer_.update(candidate, open, onset, onset_.onsetId(), onsetFrame,
                                            kHopSamples);
    if (changed) {
        const uint64_t seq = reading_.seq + 1;
        reading_ = stabilizer_.reading();
        reading_.seq = seq;
    }
    return changed;
}

}  // namespace gt::dsp
