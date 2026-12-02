#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace gt::engine {

// Debug-only recording of the raw input exactly as the analysis thread receives it (T050). Compiled
// only when GT_ENABLE_RECORDING is on, so a release build has no recording code or symbols (FR-020).
//
// Ownership: the analysis thread is the only caller of append(); the control thread calls
// start() while no recording is active and save() after stop(). The buffer is allocated once, so
// append() never allocates. save() reads only samples that append() has already published through
// the release store of `count_`.
class Recorder {
public:
    Recorder(size_t capacitySamples, uint32_t sampleRate);

    // Control thread. Discards what was recorded before and starts collecting.
    void start();
    // Control thread. Stops collecting; later append() calls do nothing.
    void stop();

    // Analysis thread. Copies up to the remaining capacity; the rest is dropped.
    void append(const float* samples, size_t count);

    // Control thread, after stop(). Writes a float WAV; returns false on I/O failure.
    bool save(const std::string& path) const;

    size_t recordedSamples() const { return count_.load(std::memory_order_acquire); }
    bool active() const { return active_.load(std::memory_order_acquire); }
    bool overflowed() const { return overflowed_.load(std::memory_order_relaxed); }

private:
    const size_t capacity_;
    const uint32_t sampleRate_;
    std::unique_ptr<float[]> buffer_;
    std::atomic<size_t> count_{0};
    std::atomic<bool> active_{false};
    std::atomic<bool> overflowed_{false};
};

}  // namespace gt::engine
