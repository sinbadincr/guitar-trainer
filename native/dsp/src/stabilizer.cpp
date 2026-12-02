#include "gt/dsp/stabilizer.h"

#include <algorithm>
#include <cmath>

#include "gt/dsp/note_mapper.h"

namespace gt::dsp {

Stabilizer::Stabilizer(float sampleRate)
    : restSamples_(static_cast<size_t>(std::ceil(kRestSeconds * sampleRate))) {}

bool Stabilizer::update(const PitchCandidate& c, bool gateOpen, bool onset, uint32_t onsetId,
                        uint64_t onsetFrame, size_t hopSamples) {
    if (onset) {
        active_ = true;
        awaitingFirst_ = true;
        belowSamples_ = 0;
        pendingNote_ = -1;
        pendingCount_ = 0;
        onsetId_ = onsetId;
        onsetFrame_ = onsetFrame;
    }
    if (!active_) return false;

    const bool inputOk = c.valid && gateOpen;
    const bool confident = inputOk && c.clarity >= kShowClarity;
    const bool keepable = inputOk && c.clarity >= kKeepClarity;

    if (confident) {
        belowSamples_ = 0;
        const NoteInfo note = mapFrequency(c.frequencyHz);

        if (awaitingFirst_ || reading_.state != kReading) {
            awaitingFirst_ = false;
            accept(c, /*resetHistory=*/true);
            return true;
        }
        if (note.midiNote == reading_.midiNote) {
            pendingNote_ = -1;
            pendingCount_ = 0;
            accept(c, /*resetHistory=*/false);
            return true;
        }
        if (note.midiNote == pendingNote_) {
            ++pendingCount_;
        } else {
            pendingNote_ = note.midiNote;
            pendingCount_ = 1;
        }
        if (pendingCount_ >= 2) {
            pendingNote_ = -1;
            pendingCount_ = 0;
            accept(c, /*resetHistory=*/true);
            return true;
        }
        return false;
    }

    if (keepable) {
        belowSamples_ = 0;
        return false;
    }

    belowSamples_ += hopSamples;
    if (belowSamples_ >= restSamples_) {
        const bool wasReading = reading_.state == kReading;
        rest();
        return wasReading;
    }
    return false;
}

void Stabilizer::accept(const PitchCandidate& c, bool resetHistory) {
    const NoteInfo note = mapFrequency(c.frequencyHz);
    if (resetHistory) {
        historyCount_ = 0;
        historyHead_ = 0;
    }
    history_[historyHead_] = note.cents;
    historyHead_ = (historyHead_ + 1) % kHistoryHops;
    if (historyCount_ < kHistoryHops) ++historyCount_;

    // First reading after an onset or a note change is unsmoothed; later hops use the median.
    const float cents = historyCount_ == 1 ? note.cents : medianCents();

    reading_.state = kReading;
    reading_.frequencyHz = c.frequencyHz;
    reading_.clarity = c.clarity;
    reading_.midiNote = note.midiNote;
    reading_.octave = note.octave;
    reading_.cents = cents;
    reading_.inTune = std::fabs(cents) <= kInTuneCents + 1e-6 ? 1 : 0;
    reading_.onsetId = onsetId_;
    reading_.onsetFrame = onsetFrame_;
}

void Stabilizer::rest() {
    const uint64_t seq = reading_.seq;
    reading_ = PitchReading{};
    reading_.seq = seq;
    active_ = false;
    awaitingFirst_ = false;
    belowSamples_ = 0;
    pendingNote_ = -1;
    pendingCount_ = 0;
    historyCount_ = 0;
    historyHead_ = 0;
}

float Stabilizer::medianCents() const {
    float sorted[kHistoryHops];
    std::copy(history_, history_ + historyCount_, sorted);
    std::sort(sorted, sorted + historyCount_);
    return sorted[historyCount_ / 2];
}

}  // namespace gt::dsp
