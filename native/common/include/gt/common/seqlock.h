#pragma once

#include <atomic>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace gt::common {

// Single-writer seqlock around a trivially copyable struct.
//
// Ownership: exactly one thread calls store(); any number of threads call load(). The writer
// never waits. A reader retries while a write is in progress, so it always returns a
// coherent copy.
//
// The payload is kept as relaxed atomic words so concurrent access is not a data race in the
// C++ memory model; the sequence counter's fences give the ordering.
template <typename T>
class Seqlock {
    static_assert(std::is_trivially_copyable_v<T>);
    static constexpr size_t kWords = (sizeof(T) + sizeof(uint64_t) - 1) / sizeof(uint64_t);

public:
    Seqlock() {
        for (auto& w : words_) w.store(0, std::memory_order_relaxed);
    }

    Seqlock(const Seqlock&) = delete;
    Seqlock& operator=(const Seqlock&) = delete;

    // Writer thread only.
    void store(const T& value) {
        uint64_t buf[kWords] = {};
        std::memcpy(buf, &value, sizeof(T));
        const uint32_t s = seq_.load(std::memory_order_relaxed);
        seq_.store(s + 1, std::memory_order_relaxed);  // odd: write in progress
        std::atomic_thread_fence(std::memory_order_release);
        for (size_t i = 0; i < kWords; ++i) {
            words_[i].store(buf[i], std::memory_order_relaxed);
        }
        seq_.store(s + 2, std::memory_order_release);  // even: write complete
    }

    // Any thread. Spins only while the writer is inside store().
    T load() const {
        uint64_t buf[kWords];
        for (;;) {
            const uint32_t s1 = seq_.load(std::memory_order_acquire);
            if (s1 & 1u) continue;
            for (size_t i = 0; i < kWords; ++i) {
                buf[i] = words_[i].load(std::memory_order_relaxed);
            }
            std::atomic_thread_fence(std::memory_order_acquire);
            const uint32_t s2 = seq_.load(std::memory_order_relaxed);
            if (s1 == s2) break;
        }
        T out;
        std::memcpy(&out, buf, sizeof(T));
        return out;
    }

private:
    std::atomic<uint32_t> seq_{0};
    std::atomic<uint64_t> words_[kWords];
};

}  // namespace gt::common
