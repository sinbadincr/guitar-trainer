#include "gt/dsp/stabilizer.h"

#include <algorithm>
#include <cmath>

#include "gt/dsp/note_mapper.h"
#include "gt/dsp/open_strings.h"

namespace gt::dsp {

Stabilizer::Stabilizer(float sampleRate)
    : restSamples_(static_cast<size_t>(std::ceil(kRestSeconds * sampleRate))) {}

void Stabilizer::reset() {
    const uint64_t seq = reading_.seq;
    reading_ = PitchReading{};
    reading_.seq = seq;
    rest();
}

bool Stabilizer::update(const StringResult& c, bool gateOpen, bool onset, uint32_t onsetId,
                        uint64_t onsetFrame, size_t hopSamples) {
    if (onset) {
        active_ = true;
        awaitingFirst_ = true;
        belowSamples_ = 0;
        pendingString_ = 0;
        pendingCount_ = 0;
        onsetId_ = onsetId;
        onsetFrame_ = onsetFrame;
        hopsSinceOnset_ = 0;
    } else {
        ++hopsSinceOnset_;
    }
    if (!active_) return false;

    const bool recognised = gateOpen && c.valid;

    if (recognised) {
        belowSamples_ = 0;

        if (awaitingFirst_ || reading_.state != kReading) {
            awaitingFirst_ = false;
            accept(c, /*resetHistory=*/true);
            return true;
        }
        if (c.string == reading_.string) {
            pendingString_ = 0;
            pendingCount_ = 0;
            accept(c, /*resetHistory=*/false);
            return true;
        }

        // A different string: ignore the tail of the same note (a harmonic of the string being
        // shown), and do not switch on the very edge of a window.
        if ((hopsSinceOnset_ > kAttackHops && harmonicOfCurrent(c)) || std::fabs(c.cents) > kRecognitionWindowCents - kEdgeHysteresisCents) {
            return false;
        }
        if (c.string == pendingString_) {
            ++pendingCount_;
        } else {
            pendingString_ = c.string;
            pendingCount_ = 1;
        }
        if (pendingCount_ >= kSwitchHops) {
            pendingString_ = 0;
            pendingCount_ = 0;
            accept(c, /*resetHistory=*/true);
            return true;
        }
        return false;
    }

    // Too short a frame to tell: keep whatever is shown, and do not count it as silence.
    if (gateOpen && c.waiting) return false;

    belowSamples_ += hopSamples;
    if (belowSamples_ >= restSamples_) {
        const bool wasReading = reading_.state == kReading;
        rest();
        return wasReading;
    }
    return false;
}

// Is the candidate a harmonic or sub-harmonic of the string being shown?
bool Stabilizer::harmonicOfCurrent(const StringResult& c) const {
    const OpenString* shown = openStringByNumber(reading_.string);
    if (shown == nullptr) return false;
    for (int m = 2; m <= 5; ++m) {
        for (int direction = 0; direction < 2; ++direction) {
            const double expected = direction == 0 ? reading_.frequencyHz * m : reading_.frequencyHz / m;
            const double cents = std::fabs(1200.0 * std::log2(c.frequencyHz / expected));
            if (cents <= kHarmonicToleranceCents) return true;
        }
    }
    return false;
}

void Stabilizer::accept(const StringResult& c, bool resetHistory) {
    const OpenString& string = *openStringByNumber(c.string);
    if (resetHistory) {
        historyCount_ = 0;
        historyHead_ = 0;
    }
    // A real change (the reading stays far from the average) restarts the average from the latest
    // hops, so the display follows a peg being turned instead of lagging behind it.
    if (historyCount_ >= 3) {
        if (std::fabs(c.cents - averageCents()) > kRetuneCents) {
            if (++retuneCount_ >= kRetuneHops) {
                retuneCount_ = 0;
                historyCount_ = 0;
                historyHead_ = 0;
            }
        } else {
            retuneCount_ = 0;
        }
    }
    history_[historyHead_] = c.cents;
    historyHead_ = (historyHead_ + 1) % kHistoryHops;
    if (historyCount_ < kHistoryHops) ++historyCount_;

    // The first reading after an onset or a string change is unsmoothed; later hops use the average.
    const float cents = historyCount_ == 1 ? c.cents : averageCents();

    reading_.state = kReading;
    reading_.string = c.string;
    reading_.frequencyHz = static_cast<float>(c.frequencyHz);
    reading_.clarity = c.clarity;
    reading_.midiNote = string.midiNote;
    reading_.octave = string.octave;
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
    pendingString_ = 0;
    pendingCount_ = 0;
    historyCount_ = 0;
    historyHead_ = 0;
    retuneCount_ = 0;
}

float Stabilizer::averageCents() const {
    double sum = 0.0;
    for (size_t i = 0; i < historyCount_; ++i) sum += history_[i];
    return historyCount_ > 0 ? static_cast<float>(sum / static_cast<double>(historyCount_)) : 0.0f;
}

}  // namespace gt::dsp
