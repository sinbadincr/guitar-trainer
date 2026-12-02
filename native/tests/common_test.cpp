#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

#include "gt/common/seqlock.h"
#include "gt/common/spsc_ring_buffer.h"

using gt::common::Seqlock;
using gt::common::SpscRingBuffer;

TEST(SpscRingBuffer, StartsEmpty) {
    SpscRingBuffer<float> ring(8);
    EXPECT_EQ(ring.readAvailable(), 0u);
    EXPECT_EQ(ring.writeAvailable(), 8u);
}

TEST(SpscRingBuffer, WritesAndReadsInOrderAcrossWrap) {
    SpscRingBuffer<int> ring(8);
    int next_write = 0;
    int next_read = 0;
    for (int round = 0; round < 20; ++round) {
        int in[5];
        for (int& v : in) v = next_write++;
        ASSERT_EQ(ring.write(in, 5), 5u);
        int out[5];
        ASSERT_EQ(ring.read(out, 5), 5u);
        for (int v : out) EXPECT_EQ(v, next_read++);
    }
}

TEST(SpscRingBuffer, FullBufferRejectsExtraAndKeepsData) {
    SpscRingBuffer<int> ring(4);
    int in[6] = {1, 2, 3, 4, 5, 6};
    EXPECT_EQ(ring.write(in, 6), 4u);
    EXPECT_EQ(ring.writeAvailable(), 0u);
    int out[4];
    EXPECT_EQ(ring.read(out, 4), 4u);
    EXPECT_EQ(out[0], 1);
    EXPECT_EQ(out[3], 4);
}

TEST(SpscRingBuffer, PeekDoesNotConsumeAndSkipDoes) {
    SpscRingBuffer<int> ring(8);
    int in[4] = {10, 20, 30, 40};
    ring.write(in, 4);
    int out[2];
    EXPECT_EQ(ring.peek(out, 2), 2u);
    EXPECT_EQ(ring.readAvailable(), 4u);
    EXPECT_EQ(ring.skip(2), 2u);
    EXPECT_EQ(ring.read(out, 2), 2u);
    EXPECT_EQ(out[0], 30);
    EXPECT_EQ(out[1], 40);
}

TEST(SpscRingBuffer, TwoThreadStressLosesNothing) {
    constexpr uint32_t kTotal = 2'000'000;
    SpscRingBuffer<uint32_t> ring(1024);

    std::thread producer([&] {
        uint32_t next = 0;
        while (next < kTotal) {
            uint32_t chunk[37];
            size_t want = 37;
            if (kTotal - next < want) want = kTotal - next;
            for (size_t i = 0; i < want; ++i) chunk[i] = next + static_cast<uint32_t>(i);
            size_t done = ring.write(chunk, want);
            next += static_cast<uint32_t>(done);
            if (done == 0) std::this_thread::yield();
        }
    });

    uint32_t expected = 0;
    bool ordered = true;
    while (expected < kTotal) {
        uint32_t chunk[64];
        size_t n = ring.read(chunk, 64);
        if (n == 0) {
            std::this_thread::yield();
            continue;
        }
        for (size_t i = 0; i < n; ++i) {
            if (chunk[i] != expected++) ordered = false;
        }
    }
    producer.join();
    EXPECT_TRUE(ordered);
    EXPECT_EQ(expected, kTotal);
}

namespace {
struct Payload {
    uint64_t a;
    uint64_t b;
    uint64_t c;
    float d;
};
}  // namespace

TEST(Seqlock, ReturnsLastStoredValue) {
    Seqlock<Payload> lock;
    EXPECT_EQ(lock.load().a, 0u);
    lock.store({1, 2, 3, 4.0f});
    Payload p = lock.load();
    EXPECT_EQ(p.a, 1u);
    EXPECT_EQ(p.c, 3u);
    EXPECT_FLOAT_EQ(p.d, 4.0f);
}

TEST(Seqlock, ReaderNeverSeesTornValue) {
    Seqlock<Payload> lock;
    std::atomic<bool> stop{false};

    std::thread writer([&] {
        for (uint64_t i = 1; i <= 1'000'000; ++i) {
            lock.store({i, i, i, static_cast<float>(i % 1000)});
        }
        stop = true;
    });

    uint64_t torn = 0;
    uint64_t last = 0;
    uint64_t backwards = 0;
    while (!stop) {
        Payload p = lock.load();
        if (p.a != p.b || p.b != p.c) ++torn;
        if (p.a < last) ++backwards;
        last = p.a;
    }
    writer.join();
    EXPECT_EQ(torn, 0u);
    EXPECT_EQ(backwards, 0u);
}
