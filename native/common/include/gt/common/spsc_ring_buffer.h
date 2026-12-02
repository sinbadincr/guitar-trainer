#pragma once

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <type_traits>

namespace gt::common {

// Single-producer / single-consumer lock-free ring buffer.
//
// Ownership: one thread calls only the producer functions (write, writeAvailable) and one
// thread calls only the consumer functions (read, peek, skip, readAvailable). The creator owns
// the object and must destroy it after both threads have stopped using it
// (data-model.md "Threading, ownership, and lifetimes").
//
// No allocation after construction. Capacity must be a power of two. Read and write
// positions are free-running counters, so a full buffer is told apart from an empty one.
template <typename T>
class SpscRingBuffer {
    static_assert(std::is_trivially_copyable_v<T>, "ring elements are copied with plain loops");

public:
    explicit SpscRingBuffer(size_t capacity)
        : capacity_(capacity), mask_(capacity - 1), data_(new T[capacity]()) {
        // Capacity is a programming constant; a bad value is a bug, not a runtime condition.
        if (capacity == 0 || (capacity & (capacity - 1)) != 0) {
            std::abort();
        }
    }

    SpscRingBuffer(const SpscRingBuffer&) = delete;
    SpscRingBuffer& operator=(const SpscRingBuffer&) = delete;

    size_t capacity() const { return capacity_; }

    // Producer: number of elements that can be written now.
    size_t writeAvailable() const {
        const size_t w = write_.load(std::memory_order_relaxed);
        const size_t r = read_.load(std::memory_order_acquire);
        return capacity_ - (w - r);
    }

    // Consumer: number of elements that can be read now.
    size_t readAvailable() const {
        const size_t r = read_.load(std::memory_order_relaxed);
        const size_t w = write_.load(std::memory_order_acquire);
        return w - r;
    }

    // Producer: writes up to `count` elements, returns how many were written.
    size_t write(const T* src, size_t count) {
        const size_t w = write_.load(std::memory_order_relaxed);
        const size_t r = read_.load(std::memory_order_acquire);
        const size_t free = capacity_ - (w - r);
        const size_t n = count < free ? count : free;
        for (size_t i = 0; i < n; ++i) {
            data_[(w + i) & mask_] = src[i];
        }
        write_.store(w + n, std::memory_order_release);
        return n;
    }

    // Consumer: copies up to `count` elements without consuming them.
    size_t peek(T* dst, size_t count) const {
        const size_t r = read_.load(std::memory_order_relaxed);
        const size_t w = write_.load(std::memory_order_acquire);
        const size_t avail = w - r;
        const size_t n = count < avail ? count : avail;
        for (size_t i = 0; i < n; ++i) {
            dst[i] = data_[(r + i) & mask_];
        }
        return n;
    }

    // Consumer: drops up to `count` elements, returns how many were dropped.
    size_t skip(size_t count) {
        const size_t r = read_.load(std::memory_order_relaxed);
        const size_t w = write_.load(std::memory_order_acquire);
        const size_t avail = w - r;
        const size_t n = count < avail ? count : avail;
        read_.store(r + n, std::memory_order_release);
        return n;
    }

    // Consumer: reads and consumes up to `count` elements.
    size_t read(T* dst, size_t count) {
        const size_t n = peek(dst, count);
        read_.store(read_.load(std::memory_order_relaxed) + n, std::memory_order_release);
        return n;
    }

private:
    const size_t capacity_;
    const size_t mask_;
    std::unique_ptr<T[]> data_;
    // Separate cache lines so the two threads do not false-share their counters.
    alignas(64) std::atomic<size_t> write_{0};
    alignas(64) std::atomic<size_t> read_{0};
};

}  // namespace gt::common
