#pragma once

#include <cstddef>
#include <cstdint>

namespace gt::dsp {

// Onset = the gate opening, or a rise of at least 9 dB over the previous ~20 ms while the gate
// is open (a re-pluck). Each onset gets an increasing id starting at 1 (research R6).
class OnsetDetector {
public:
    static constexpr float kRiseDb = 9.0f;
    static constexpr size_t kHistoryHops = 4;     // 4 hops of 256 samples = 21 ms at 48 kHz
    static constexpr size_t kRefractoryHops = 8;  // one pluck attack must not fire twice

    // Call once per hop with that hop's level. Returns true if this hop starts an onset.
    bool update(float levelDb, bool gateOpen, bool gateJustOpened) {
        if (refractory_ > 0) --refractory_;

        bool onset = false;
        if (gateOpen) {
            if (gateJustOpened) {
                onset = true;
            } else if (refractory_ == 0 && filled_ >= kHistoryHops &&
                       levelDb - history_[head_] >= kRiseDb) {
                onset = true;
            }
        }

        history_[head_] = levelDb;  // head_ holds the oldest entry until overwritten
        head_ = (head_ + 1) % kHistoryHops;
        if (filled_ < kHistoryHops) ++filled_;

        if (onset) {
            ++id_;
            refractory_ = kRefractoryHops;
        }
        return onset;
    }

    uint32_t onsetId() const { return id_; }

    void reset() {
        head_ = 0;
        filled_ = 0;
        refractory_ = 0;
    }

private:
    float history_[kHistoryHops] = {};
    size_t head_ = 0;
    size_t filled_ = 0;
    size_t refractory_ = 0;
    uint32_t id_ = 0;
};

}  // namespace gt::dsp
