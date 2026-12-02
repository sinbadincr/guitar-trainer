#pragma once

#include <semaphore.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>

#include <oboe/Oboe.h>

#include "gt/common/spsc_ring_buffer.h"

namespace gt::engine {

// One entry per audio callback: where its first sample sits in the stream and when the
// callback ran (CLOCK_MONOTONIC). Used by latency measurement (research R8).
struct CallbackTiming {
    uint64_t firstFrame;
    int64_t deliverNs;
};

using SampleRing = gt::common::SpscRingBuffer<float>;
using TimingRing = gt::common::SpscRingBuffer<CallbackTiming>;

enum class InputPath : int { None = 0, Exclusive = 1, Shared = 2 };

struct InputInfo {
    InputPath path = InputPath::None;
    int sampleRate = 0;
    int burstFrames = 0;
    int xruns = 0;
    int ringOverflows = 0;   // samples the analysis thread was too slow to take
    bool healthy = false;    // stream is open and running
    int lastOpenError = 0;   // oboe::Result of the last failed open, 0 if none
};

// Microphone input through Oboe: Exclusive + LowLatency, 48 kHz mono float, Unprocessed preset
// with VoiceRecognition and Shared fallbacks (research R1).
//
// The data callback only copies samples into `samples`, pushes a CallbackTiming and posts the
// semaphore once a full hop is available. It never allocates, locks, logs or calls JNI
// (constitution Principle II, data-model.md "Threading, ownership, and lifetimes").
//
// Control functions (open, close, info) are called from one control thread. A disconnect is
// handled on an Oboe-owned thread, which reopens the stream.
class AudioInput {
public:
    AudioInput(SampleRing& samples, TimingRing& timing, sem_t& hopAvailable, size_t hopSamples);
    ~AudioInput();

    AudioInput(const AudioInput&) = delete;
    AudioInput& operator=(const AudioInput&) = delete;

    // Opens and starts the stream. Returns an oboe::Result value (0 = OK).
    int open();
    void close();

    InputInfo info();

private:
    class Callbacks;

    oboe::Result openLocked();
    void handleDisconnect();

    SampleRing& samples_;
    TimingRing& timing_;
    sem_t& hopAvailable_;
    const size_t hopSamples_;

    std::shared_ptr<Callbacks> callbacks_;
    std::mutex mutex_;  // guards stream_ and the fields below; never taken by the audio callback
    std::shared_ptr<oboe::AudioStream> stream_;
    InputPath path_ = InputPath::None;
    int lastOpenError_ = 0;
    std::atomic<bool> closing_{false};
    std::atomic<bool> healthy_{false};

    // Written by the audio callback, read by info().
    std::atomic<int> overflows_{0};
    uint64_t framesDelivered_ = 0;  // audio thread only
};

}  // namespace gt::engine
