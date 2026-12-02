#include "recorder.h"

#include <algorithm>
#include <cstring>

#include "gt/common/wav_io.h"

namespace gt::engine {

Recorder::Recorder(size_t capacitySamples, uint32_t sampleRate)
    : capacity_(capacitySamples), sampleRate_(sampleRate), buffer_(new float[capacitySamples]()) {}

void Recorder::start() {
    active_.store(false, std::memory_order_release);
    count_.store(0, std::memory_order_release);
    overflowed_.store(false, std::memory_order_relaxed);
    active_.store(true, std::memory_order_release);
}

void Recorder::stop() { active_.store(false, std::memory_order_release); }

void Recorder::append(const float* samples, size_t count) {
    if (!active_.load(std::memory_order_acquire)) return;
    const size_t used = count_.load(std::memory_order_relaxed);
    const size_t room = capacity_ - used;
    const size_t n = std::min(count, room);
    if (n < count) overflowed_.store(true, std::memory_order_relaxed);
    if (n == 0) return;
    std::memcpy(buffer_.get() + used, samples, n * sizeof(float));
    count_.store(used + n, std::memory_order_release);
}

bool Recorder::save(const std::string& path) const {
    return gt::common::writeFloatWav(path, buffer_.get(), count_.load(std::memory_order_acquire), sampleRate_);
}

}  // namespace gt::engine
